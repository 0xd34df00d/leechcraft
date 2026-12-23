/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "chattabsmanager.h"
#include <QTextDocument>
#include <QWebEngineProfile>
#include <QtDebug>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <util/compat/functional.h>
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include <util/xpc/sessionprops.h>
#include "util/azoth/util.h"
#include "interfaces/azoth/iclentry.h"
#include "components/managers/entriesmanager.h"
#include "components/managers/messagesmanager.h"
#include "core.h"
#include "roles.h"
#include "xmlsettingsmanager.h"
#include "avatarsmanager.h"
#include "hooksinstance.h"
#include "interfaces/core/icoretabwidget.h"

namespace LC::Azoth
{
	namespace
	{
		bool ShouldOpenMucJoin (ICLEntry& entry)
		{
			if (entry.GetEntryType () != ICLEntry::EntryType::MUC)
				return false;

			if (!qobject_ref_cast<IMUCEntry> (entry.GetQObject ()).IsAutojoined ())
				return true;

			return XmlSettingsManager::Instance ().property ("OpenTabsForAutojoin").toBool ();
		}
	}

	ChatTabsManager::ChatTabsManager (const Deps& deps, QObject *parent)
	: QObject { parent }
	, AvatarsManager_ { &deps.Avatars_ }
	, FontsWidget_ { &deps.FontsWidget_ }
	, Profile_ { new QWebEngineProfile { this } }
	, Entries_ { deps.Entries_ }
	, ActiveEntryTracker_ { *this, deps.Entries_ }
	{
		XmlSettingsManager::Instance ().RegisterObject ("CustomMUCStyle",
				this, "chatWindowStyleChanged");

		auto regStyle = [this] (const QByteArray& style)
		{
			XmlSettingsManager::Instance ().RegisterObject (style,
					this, "chatWindowStyleChanged");
			XmlSettingsManager::Instance ().RegisterObject (style + "Variant",
					this, "chatWindowStyleChanged");
		};
		regStyle ("ChatWindowStyle");
		regStyle ("MUCWindowStyle");

		connect (&Entries_,
				&EntriesManager::strongestIdChanged,
				this,
				[this] (const GlobalConventionalId& oldId, const GlobalConventionalId& newId)
				{
					MergeTabs (oldId, newId);
					if (EverOpened_.remove (oldId))
						EverOpened_ << newId;
				});

		connect (&Entries_,
				&EntriesManager::added,
				this,
				[this] (const QList<ICLEntry*>& entries)
				{
					for (const auto entry : entries)
					{
						const auto& id = entry->GetGlobalStrongestId ();
						if (const auto tab = Entry2Tab_.value (id))
							tab->ReinitEntry ();

						if (RestoreInfo_.contains (id) || ShouldOpenMucJoin (*entry))
							OpenChat (*entry, false);
					}
				});

		connect (&Entries_,
				&EntriesManager::aboutToBeRemoved,
				this,
				[this] (const QList<ICLEntry*>& entries)
				{
					for (const auto entry : entries)
						if (const auto tab = Entry2Tab_.value (entry->GetGlobalStrongestId ()))
							tab->HandleEntryRemoval ();

					if (XmlSettingsManager::Instance ().property ("CloseConfOnLeave").toBool ())
						for (const auto entry : entries)
							if (entry->GetEntryType () == ICLEntry::EntryType::MUC)
								CloseChat (*entry, false);
				});

		connect (&deps.Messages_,
				&MessagesManager::receivedMessage,
				this,
				[this] (const IMessage& msg, const IncomingMessageInfo& info)
				{
					const auto type = msg.GetMessageType ();
					const auto isOpeningMessage = type == IMessage::Type::ChatMessage ||
							(type == IMessage::Type::MUCMessage && info.IsHighlight_);

					const auto& entry = qobject_ref_cast<ICLEntry> (msg.ParentCLEntry ());
					const auto entryId = entry.GetGlobalStrongestId ();
					if (isOpeningMessage && XmlSettingsManager::Instance ().property ("OpenTabOnNewMsg").toBool ())
					{
						if (!Entry2Tab_.contains (entryId))
							OpenChat (entry, false);
					}

					if (const auto tab = Entry2Tab_.value (entryId))
						tab->HandleIncomingMessage (msg, info);
				});
		connect (&deps.Messages_,
				&MessagesManager::sentChatMessage,
				this,
				[this] (const IMessage& msg)
				{
					const auto entryId = qobject_ref_cast<ICLEntry> (msg.ParentCLEntry ()).GetGlobalStrongestId ();
					if (const auto tab = Entry2Tab_.value (entryId))
						tab->HandleOutgoingChatMessage (msg);
				});

		connect (&HooksInstance::Instance (),
				&Hooks::consideringAsUnread,
				this,
				[this] (const IMessage& msg, Hooks::CancellationFlag& cancel)
				{
					if (IsAttendedChat (qobject_cast<ICLEntry*> (msg.ParentCLEntry ())))
						cancel ();
				});
	}

	const ActiveEntryTracker& ChatTabsManager::GetActiveEntryTracker () const
	{
		return ActiveEntryTracker_;
	}

	QWidget* ChatTabsManager::OpenChat (const QModelIndex& ti)
	{
		const auto entryObj = ti.data (CLREntryObject).value<QObject*> ();
		return OpenChat (qobject_ref_cast<ICLEntry> (entryObj), true);
	}

	ChatTab* ChatTabsManager::OpenChat (const ICLEntry& entry, bool fromUser)
	{
		const auto& id = entry.GetGlobalStrongestId ();

		std::move_only_function<void (ChatTab&)> restorer = [] (ChatTab&) {};
		if (const auto pos = RestoreInfo_.find (id);
			pos != RestoreInfo_.end ())
		{
			restorer = [info = std::move (*pos)] (ChatTab& tab)
			{
				Util::SetSessionProps (tab, info.Props_);
				if (!info.Variant_.isEmpty ())
					tab.selectVariant (info.Variant_);
				tab.prepareMessageText (info.MsgText_);
			};
			RestoreInfo_.erase (pos);
		}

		if (Entry2Tab_.contains (id))
		{
			auto tab = Entry2Tab_ [id];
			restorer (*tab);
			emit tab->raiseTab ();
			if (fromUser)
				tab->UserRequestedInteraction ();
			return tab;
		}

		EverOpened_ << id;

		QPointer tab (new ChatTab (entry, entry.GetParentAccount (), AvatarsManager_, Entries_, FontsWidget_, Profile_));
		restorer (*tab);
		Entry2Tab_ [id] = tab;

		connect (tab,
				&ChatTab::needToClose,
				this,
				[this, tab] { CloseChatTab (tab, true); });

		connect (tab,
				&ChatTab::entryMadeCurrent,
				this,
				&ChatTabsManager::entryMadeCurrent);
		connect (tab,
				&ChatTab::entryMadeActive,
				this,
				&ChatTabsManager::entryMadeActive);
		connect (tab,
				&ChatTab::entryLostCurrent,
				this,
				&ChatTabsManager::entryLostCurrent);

		IRootWindowsManager::AddTabFlags flags {};
		if (!fromUser)
		{
			tab->SkipNextActivation ();
			if (!XmlSettingsManager::Instance ().property ("JumpToNewTabOnOpen").toBool ())
				flags |= IRootWindowsManager::AddTabFlag::Background;
		}
		GetProxyHolder ()->GetRootWindowsManager ()->AddTab (tab->ReformatTitle (), tab, flags);

		tab->HasBeenAdded ();

		return tab;
	}

	void ChatTabsManager::CloseChat (const ICLEntry& entry, bool fromUser)
	{
		if (const auto& id = entry.GetGlobalStrongestId ();
			const auto tab = Entry2Tab_.value (id))
			CloseChatTab (tab, fromUser);
	}

	bool ChatTabsManager::IsAttendedChat (const ICLEntry *entry) const
	{
		const auto tab = Entry2Tab_.value (entry->GetGlobalStrongestId ());
		return tab && tab->GetInteractionState () >= ChatTab::InteractionState::Attended;
	}

	bool ChatTabsManager::IsCurrentChat (const GlobalStrongestId& id) const
	{
		const auto tab = Entry2Tab_.value (id);
		return tab && tab->GetInteractionState () >= ChatTab::InteractionState::Current;
	}

	bool ChatTabsManager::HasChatBeenOpened (const GlobalStrongestId& id) const
	{
		return EverOpened_.contains (id);
	}

	ChatTab* ChatTabsManager::GetChatTab (const GlobalStrongestId& entryId) const
	{
		return Entry2Tab_ [entryId];
	}

	void ChatTabsManager::EnqueueRestoreInfos (const QList<RestoreChatInfo>& infos)
	{
		for (const RestoreChatInfo& info : infos)
		{
			const auto entryObj = Entries_.GetEntryOrNull (info.EntryId_);
			RestoreInfo_.emplace (info.EntryId_, info);
			if (entryObj)
				OpenChat (*entryObj, false);
		}
	}

	std::optional<QString> ChatTabsManager::GetSelectedVariant (ICLEntry *entry) const
	{
		const auto tab = Entry2Tab_ [entry->GetGlobalStrongestId ()];
		if (!tab)
			return {};

		return tab->GetSelectedVariant ();
	}

	void ChatTabsManager::CloseChatTab (ChatTab *tab, bool fromUser)
	{
		emit tab->removeTab ();

		Entry2Tab_.removeIf ([tab] (const auto& it) { return it.value () == tab; });

		tab->deleteLater ();

		if (fromUser &&
				XmlSettingsManager::Instance ().property ("LeaveConfOnClose").toBool ())
		{
			if (const auto muc = tab->GetEntry<IMUCEntry> ())
				muc->Leave ();
		}
	}

	void ChatTabsManager::MergeTabs (const GlobalStrongestId& oldId, const GlobalStrongestId& newId)
	{
		emit tabsIdsAboutToChange (oldId, newId);

		const auto surviving = Entry2Tab_.take (oldId);
		if (!surviving)
		{
			if (const auto resurrected = Entry2Tab_.value (newId))
			{
				resurrected->ReinitEntry ();
				resurrected->ResyncLogs ();
			}
			return;
		}

		surviving->UpdateEntryId (newId);

		// the target of the rename is not in the roster, hence its tab is stale and is being detached
		const auto detached = std::exchange (Entry2Tab_ [newId], surviving);
		if (!detached)
			return;

		detached->DetachFromEntry ();

		const auto detachedDoc = detached->getMsgEdit ()->document ();
		if (const auto survivingEdit = surviving->getMsgEdit ();
			!detachedDoc->isEmpty () && survivingEdit->document ()->isEmpty ())
			survivingEdit->setHtml (detachedDoc->toHtml ());

		surviving->ResyncLogs ();

		const auto detachedState = detached->GetInteractionState ();
		const auto wasCurrent = detachedState >= ChatTab::InteractionState::Current;
		const auto wasActive = detachedState >= ChatTab::InteractionState::Active;

		const auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
		const auto sameWindow = rootWM->GetWindowForTab (surviving) == rootWM->GetWindowForTab (detached);
		const auto keepsForeground = sameWindow || !surviving->isActiveWindow ();
		if (wasActive || (wasCurrent && keepsForeground))
		{
			if (detachedState == ChatTab::InteractionState::Active && sameWindow)
				surviving->SkipNextActivation ();

			if (const auto itw = rootWM->GetTabWidgetForTab (surviving))
				itw->SetCurrentTab (surviving);

			if (wasActive)
				emit surviving->raiseTab ();
		}

		CloseChatTab (detached, false);

		if (wasCurrent && surviving->GetInteractionState () < ChatTab::InteractionState::Current)
			emit entryLostCurrent (newId);
	}

	void ChatTabsManager::chatWindowStyleChanged ()
	{
		QSet<QString> params;
		auto upSet = [&params] (const QByteArray& style)
		{
			params << XmlSettingsManager::Instance ()
					.property (style).toString ();
			params << XmlSettingsManager::Instance ()
					.property (style + "Variant").toString ();
		};
		upSet ("ChatWindowStyle");
		upSet ("MUCWindowStyle");

		const auto custId = XmlSettingsManager::Instance ()
					.property ("CustomMUCStyle").toBool () ? "t"_qs : "f"_qs;
		params << custId;

		if (params == StyleParams_)
			return;

		StyleParams_ = params;
		for (const auto& tab : Entry2Tab_)
			tab->PrepareTheme ();
	}
}
