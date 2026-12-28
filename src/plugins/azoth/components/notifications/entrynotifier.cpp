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
#include "interfaces/azoth/ihavecontactmood.h"
#include "interfaces/azoth/ihavecontacttune.h"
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
		template<typename Event>
		auto ForwardAs (NotificationsManager& notifications, typename Event::Kind kind)
		{
			return [&notifications, kind] (ICLEntry& entry, const QString& msg)
			{
				notifications.Notify (entry, Event { .Message_ = Util::PlainTextString { msg }, .Kind_ = kind });
			};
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
					auto& emitter = acc.GetAccountEmitter ();
					connect (&emitter,
							&Emitters::Account::statusChanged,
							this,
							[&] (const EntryStatus& status)
							{
								if (status.State_ == SOffline)
									LastAccountStatusChange_.remove (&acc);
								else if (!LastAccountStatusChange_.contains (&acc))
									LastAccountStatusChange_ [&acc] = QDateTime::currentDateTime ();
							});

					connect (&emitter,
							&Emitters::Account::authorizationRequested,
							this,
							[this] (ICLEntry& entry, const QString& msg)
							{
								/* TODO go through new typed hooks
								const auto& proxy = std::make_shared<Util::DefaultHookProxy> ();
								emit hookGotAuthRequest (proxy, entryObj, msg);
								if (proxy->IsCancelled ())
									return;
									*/
								Notifications_.Notify (entry, AuthRequest { Util::PlainTextString { msg } });
							});

					connect (&emitter,
							&Emitters::Account::itemSubscribed,
							this,
							ForwardAs<TheirSubscription> (Notifications_, TheirSubscription::Kind::Subscribed));
					connect (&emitter,
							qOverload<ICLEntry&, const QString&> (&Emitters::Account::itemUnsubscribed),
							this,
							ForwardAs<TheirSubscription> (Notifications_, TheirSubscription::Kind::Unsubscribed));
					connect (&emitter,
							&Emitters::Account::itemGrantedSubscription,
							this,
							ForwardAs<OurSubscription> (Notifications_, OurSubscription::Kind::Granted));
					connect (&emitter,
							&Emitters::Account::itemCancelledSubscription,
							this,
							ForwardAs<OurSubscription> (Notifications_, OurSubscription::Kind::Cancelled));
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

					const auto notifyPepChange = [&]<typename T> (const std::optional<T>& info)
					{
						if (IsOnline (entry.GetStatus ().State_))
							Notifications_.Notify (entry, info ? PepChange<T> { PepSet { *info } } : PepClear<T> {});
					};

					if (const auto ihca = entry.GetAs<IHaveContactActivity> ())
						connect (&ihca->GetContactActivityEmitter (),
								&Emitters::ContactActivity::activityChanged,
								this,
								notifyPepChange);
					if (const auto ihcl = entry.GetAs<IHaveContactLocation> ())
						connect (&ihcl->GetContactLocationEmitter (),
								&Emitters::ContactLocation::locationChanged,
								this,
								notifyPepChange);
					if (const auto ihcl = entry.GetAs<IHaveContactMood> ())
						connect (&ihcl->GetContactMoodEmitter (),
								&Emitters::ContactMood::moodChanged,
								this,
								notifyPepChange);
					if (const auto ihcl = entry.GetAs<IHaveContactTune> ())
						connect (&ihcl->GetContactTuneEmitter (),
								&Emitters::ContactTune::tuneChanged,
								this,
								notifyPepChange);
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
