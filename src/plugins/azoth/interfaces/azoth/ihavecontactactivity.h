/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contactactivity.h>

namespace LC
{
namespace Azoth
{
	struct ActivityInfo;

	/** @brief Interface for contacts announcing their current activity.
	 *
	 * This interface should be implemented by those contact list entries
	 * (ICLEntry objects) that support providing information about their
	 * current activity.
	 *
	 * Different variants of an entry (as per `ICLEntry::Variants()`) can
	 * have different activities, so the exact variant is specified both when
	 * announcing the activity change via `Emitters::ContactActivity::activityChanged()`
	 * and when retrieving the activity via `GetUserActivity()`.
	 *
	 * @sa ICLEntry
	 * @sa IHaveContactMood
	 * @sa IHaveContactTune
	 * @sa ActivityInfo
	 */
	class IHaveContactActivity
	{
	protected:
		Emitters::ContactActivity ActivityEmitter_;

		virtual ~IHaveContactActivity () = default;
	public:
		Emitters::ContactActivity& GetContactActivityEmitter () { return ActivityEmitter_; }

		/** @brief Returns the user activity at the given \em variant.
		 *
		 * If the contact does not announce any activity on this
		 * \em variant, an empty ActivityInfo structure is returned, that
		 * is, with empty ActivityInfo::General_ field.
		 *
		 * @param[in] variant The variant to query
		 * @return The information about the activity of the given
		 * \em variant.
		 */
		virtual ActivityInfo GetUserActivity (const QString& variant) const = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactActivity,
		"org.LeechCraft.Azoth.IHaveContactActivity/1.0")


