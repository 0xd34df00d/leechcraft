/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "notificationclose.h"
#include <algorithm>
#include <utility>
#include <QObject>
#include <QPointer>
#include <QVariant>
#include <interfaces/structures.h>
#include "entityconstants.h"

namespace LC::Util
{
	namespace detail
	{
		struct NotificationCloseWatch
		{
			const QPointer<QObject> Context_;
			const NotificationCloseHandler_t Handler_;

			int Holds_ = 0;
			NotificationCloseReason Reason_ = NotificationCloseReason::NotShown;
			bool IsClosed_ = false;

			~NotificationCloseWatch ()
			{
				Close ();
			}

			void Close ()
			{
				if (std::exchange (IsClosed_, true) || !Context_)
					return;

				QMetaObject::invokeMethod (Context_.data (),
						[handler = Handler_, reason = Reason_] { handler (reason); },
						Qt::QueuedConnection);
			}
		};
	}

	namespace
	{
		using Watch_ptr = std::shared_ptr<detail::NotificationCloseWatch>;
	}

	void WatchNotificationClose (Entity& notification, QObject *context, NotificationCloseHandler_t handler)
	{
		auto watch = std::make_shared<detail::NotificationCloseWatch> (context, std::move (handler));
		notification.Additional_ [EF::NotificationCloseWatch] = QVariant::fromValue (std::move (watch));
	}

	struct NotificationHold::Impl
	{
		Watch_ptr Watch_;

		~Impl ()
		{
			Release (NotificationCloseReason::NotShown);
		}

		void Release (NotificationCloseReason reason)
		{
			const auto watch = std::exchange (Watch_, {});
			if (!watch)
				return;

			watch->Reason_ = std::max (watch->Reason_, reason);
			if (!--watch->Holds_)
				watch->Close ();
		}
	};

	NotificationHold::NotificationHold (const Entity& notification)
	{
		auto watch = notification.Additional_ [EF::NotificationCloseWatch].value<Watch_ptr> ();
		if (!watch)
			return;

		++watch->Holds_;
		Impl_ = std::make_shared<Impl> (std::move (watch));
	}

	void NotificationHold::Release (NotificationCloseReason reason)
	{
		if (Impl_)
			Impl_->Release (reason);
	}
}
