/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include "../azothutilconfig.h"
#include <interfaces/azoth/moodinfo.h>

namespace LC::Azoth::Emitters
{
	class AZOTH_UTIL_API ContactMood final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;
	signals:
		/** @brief Notifies that the mood of the contact has changed.
		 *
		 * This signal is only emitted iff the protocol learns of a
		 * genuinely new mood advertised by the contact.
		 *
		 * This signal is _not_ emitted when the mood changes
		 * because of our own status or connectivity change (i.e. if we
		 * go offline).
		 */
		void moodChanged (const std::optional<MoodInfo>& mood);
	};
}
