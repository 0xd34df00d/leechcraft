/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "entrynotifier.h"
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include "interfaces/azoth/iextselfinfoaccount.h"
#include "interfaces/azoth/ihaveattention.h"
#include "interfaces/azoth/ihavecontactactivity.h"
#include "interfaces/azoth/ihavecontactlocation.h"
#include "interfaces/azoth/locationinfo.h"
#include "util/azoth/util.h"
#include "components/managers/accountsmanager.h"
#include "components/managers/entriesmanager.h"
#include "components/managers/messagesmanager.h"
#include "notificationsmanager.h"
#include "types.h"

namespace LC::Azoth::Notifications
{
	namespace
	{
		LocationChange MakeEvent (const LocationInfo& location)
		{
			if (location.IsEmpty ())
				return LocationClear {};

			LocationUpdate result {};

			if (location.Longitude_ && location.Latitude_)
				result.GeoPos_ = LocationUpdate::GeoPos { .Lon_ = *location.Longitude_, .Lat_ = *location.Latitude_ };

			const std::array fields
			{
				std::pair { &LocationInfo::Country_, &LocationUpdate::Country_ },
				std::pair { &LocationInfo::Region_, &LocationUpdate::Region_ },
				std::pair { &LocationInfo::Locality_, &LocationUpdate::Locality_ },
				std::pair { &LocationInfo::Description_, &LocationUpdate::Description_ },
				std::pair { &LocationInfo::Text_, &LocationUpdate::Text_ },
			};
			for (const auto& [source, target] : fields)
				if (const auto& value = location.*source;
					!value.IsEmpty ())
					result.*target = value;

			return result;
		}
	}

	EntryNotifier::EntryNotifier (const AccountsManager& accounts,
			const EntriesManager& entries,
			const MessagesManager& messages,
			NotificationsManager& notifications,
			QObject* parent)
	: QObject { parent }
	, Notifications_ { notifications }
	{
		connect (&messages,
				&MessagesManager::receivedMessage,
				this,
				&EntryNotifier::HandleMessage);

		accounts.OnEachAccount (*this,
				[this] (IAccount& acc)
				{
					connect (&acc.GetAccountEmitter (),
							&Emitters::Account::statusChanged,
							this,
							[&] (const EntryStatus& status)
							{
								if (status.State_ == SOffline)
									LastAccountStatusChange_.remove (&acc);
								else if (!LastAccountStatusChange_.contains (&acc))
									LastAccountStatusChange_ [&acc] = QDateTime::currentDateTime ();
							});
				});
		connect (&accounts,
				&AccountsManager::accountRemoved,
				this,
				[this] (IAccount& acc) { LastAccountStatusChange_.remove (&acc); });

		entries.OnEachEntry (*this,
				[this] (ICLEntry& entry)
				{
					const auto& emitter = entry.GetCLEntryEmitter ();
					connect (&emitter,
							&Emitters::CLEntry::statusChanged,
							this,
							std::bind_front (&EntryNotifier::HandleStatus, this, std::ref (entry)));
					if (const auto status = entry.GetStatus ();
						status.State_ != SOffline)
						HandleStatus (entry, status, entry.Variants ().value (0));

					if (const auto iha = entry.GetAs<IHaveAttention> ())
						connect (&iha->GetAttentionEmitter (),
								&Emitters::Attention::attentionDrawn,
								this,
								[&] (const auto& text) { Notifications_.Notify (entry, AttentionRequest { text }); });

					if (const auto ihca = entry.GetAs<IHaveContactActivity> ())
						connect (&ihca->GetContactActivityEmitter (),
								&Emitters::ContactActivity::activityChanged,
								this,
								[&] (const std::optional<ActivityInfo>& activity)
								{
									if (!IsOnline (entry.GetStatus ().State_))
										return;

									if (activity)
										Notifications_.Notify (entry, ActivityUpdate { *activity });
									else
										Notifications_.Notify (entry, ActivityClear {});
								});

					if (const auto ihcl = entry.GetAs<IHaveContactLocation> ())
						connect (&ihcl->GetContactLocationEmitter (),
								&Emitters::ContactLocation::locationChanged,
								this,
								[&] (const std::optional<LocationInfo>& location)
								{
									if (IsOnline (entry.GetStatus ().State_))
										Notifications_.Notify (entry, MakeEvent (location.value_or ({})));
								});
				});
	}

	namespace
	{
		ICLEntry& GetConversation (const IMessage& msg)
		{
			const auto ptr = msg.GetMessageType () == IMessage::Type::MUCMessage ?
					msg.ParentCLEntry () :
					msg.OtherPart ();
			return qobject_ref_cast<ICLEntry> (ptr);
		}

		IncomingMessage::Kind GetMessageKind (const IMessage& msg, const IncomingMessageInfo& info)
		{
			if (msg.GetMessageType () == IMessage::Type::ChatMessage)
				return IncomingMessage::Kind::Chat;

			return info.IsHighlight_ ? IncomingMessage::Kind::MucHighlight : IncomingMessage::Kind::Muc;
		}
	}

	void EntryNotifier::HandleMessage (const IMessage& msg, const IncomingMessageInfo& info)
	{
		if (!info.IsUnread_)
			return;

		Notifications_.Notify (GetConversation (msg),
				{
					.Actor_ = qobject_ref_cast<ICLEntry> (msg.OtherPart ()),
					.Message_ = Util::PlainTextString { msg.GetBody () },
					.Kind_ = GetMessageKind (msg, info),
				});
	}

	void EntryNotifier::HandleStatus (ICLEntry& entry, const EntryStatus& status, const QString& variant)
	{
		const auto acc = entry.GetParentAccount ();
		if (!LastAccountStatusChange_.contains (acc) ||
				LastAccountStatusChange_ [acc].secsTo (QDateTime::currentDateTime ()) < 5)
			return;

		if (const auto extAcc = qobject_cast<IExtSelfInfoAccount*> (entry.GetParentAccount ()->GetQObject ());
			extAcc && extAcc->GetSelfContact () == entry.GetQObject ())
			return;

		Notifications_.Notify (entry,
				StatusChange
				{
					.Variant_ = variant,
					.Message_ = status.StatusString_,
					.State_ = status.State_,
				});
	}
}
