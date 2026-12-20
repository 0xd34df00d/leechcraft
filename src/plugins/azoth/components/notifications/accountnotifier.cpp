/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "accountnotifier.h"
#include "components/managers/accountsmanager.h"
#include "notificationsmanager.h"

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

	AccountNotifier::AccountNotifier (const AccountsManager& accounts, NotificationsManager& notifications, QObject *parent)
	: QObject { parent }
	, Notifications_ { notifications }
	{
		accounts.OnEachAccount (*this,
				[this] (IAccount& acc)
				{
					auto& emitter = acc.GetAccountEmitter ();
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
	}
}
