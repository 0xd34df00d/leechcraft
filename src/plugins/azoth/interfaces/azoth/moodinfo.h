/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QString>
#include <util/sll/richtextstring.h>

namespace LC
{
namespace Azoth
{
	/** @brief Describes contact mood information.
	 *
	 * It is modeled after XMPP XEP-0107, so please refer to
	 * http://xmpp.org/extensions/xep-0107.html for more information.
	 */
	struct MoodInfo
	{
		/** @brief Mood name as per XEP-0107.
		 *
		 * If this field is empty, the entry is considered to have stopped
		 * publishing mood information.
		 */
		QString Mood_;

		/** @brief Optional contact-set text accompanying the mood.
		 */
		Util::PlainTextString Text_;

		bool operator== (const MoodInfo& other) const = default;
	};
}
}
