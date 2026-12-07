/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <functional>
#include <memory>
#include <util/compat/functional.h>
#include "xpcconfig.h"

class QObject;

namespace LC
{
	struct Entity;
}

namespace LC::Util
{
	/** @brief Why a notification is not shown any more.
	 *
	 * The reasons go from the weakest to the strongest. A notification
	 * shown in several places closes with the strongest of the reasons
	 * these places gave.
	 */
	enum class NotificationCloseReason
	{
		/** @brief Nothing showed it, or what showed it gave no reason.
		 */
		NotShown,

		/** @brief Its time ran out.
		 */
		Expired,

		/** @brief Its closing was requested, see `LC::Mimes::NotificationClose`.
		 */
		Cancelled,

		/** @brief The user dismissed it.
		 */
		Dismissed,

		/** @brief A newer notification with the same ID took its place.
		 */
		Replaced,
	};

	using NotificationCloseHandler_t = std::copyable_function<void (NotificationCloseReason) const>;

	/** @brief Has `handler` called when `notification` closes.
	 *
	 * A notification closes when the last hold on it is released, see
	 * `NotificationHold`. One that is never held closes when its last
	 * copy is destroyed.
	 *
	 * `handler` is called exactly once, with the strongest of the reasons
	 * the holds were released for. The call comes from the event loop of
	 * the thread of `context`, and not at all if `context` is destroyed
	 * by then.
	 *
	 * @param notification A notification that has not been sent yet.
	 */
	UTIL_XPC_API void WatchNotificationClose (Entity& notification,
			QObject *context, NotificationCloseHandler_t handler);

	/** @brief Keeps a notification from closing.
	 *
	 * Whatever shows a notification, like a popup or a row in a list,
	 * takes a hold on it before returning from the handling of the
	 * notification, and releases the hold once it does not show the
	 * notification any more. That lets `WatchNotificationClose()` tell
	 * when the notification closes. A notification nobody watches may be
	 * held as well, to no effect.
	 *
	 * Copies are the same hold. If it has not been released by the time
	 * the last copy is destroyed, it is released then, for
	 * `NotificationCloseReason::NotShown`.
	 */
	class UTIL_XPC_API NotificationHold
	{
		struct Impl;
		std::shared_ptr<Impl> Impl_;
	public:
		/** @brief Makes a hold on nothing.
		 */
		NotificationHold () = default;

		explicit NotificationHold (const Entity& notification);

		/** @brief Releases the hold for `reason`.
		 *
		 * Only the first call counts.
		 */
		void Release (NotificationCloseReason reason);
	};
}
