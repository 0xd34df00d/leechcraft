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

		/** @brief Returns the user activity.
		 *
		 * What is returned when the contact is offline is undefined.
		 * It might be an empty activity, or it might be the last known
		 * one.
		 */
		virtual std::optional<ActivityInfo> GetUserActivity () const = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactActivity,
		"org.LeechCraft.Azoth.IHaveContactActivity/1.0")
