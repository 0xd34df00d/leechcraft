/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <interfaces/azoth/activityinfo.h>
#include "../azothutilconfig.h"

namespace LC::Azoth::Emitters
{
	class AZOTH_UTIL_API ContactActivity final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;
	signals:
		/** @brief Notifies that the activity of the contact has changed.
		 *
		 * This signal is only emitted iff the protocol learns of a
		 * genuinely new activity advertised by the contact.
		 *
		 * This signal is _not_ emitted when the activity changes
		 * because of our own status or connectivity change (i.e. if we
		 * go offline).
		 */
		void activityChanged (const std::optional<ActivityInfo>& activity);
	};
}
