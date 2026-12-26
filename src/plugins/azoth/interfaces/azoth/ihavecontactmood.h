/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contactmood.h>

namespace LC
{
namespace Azoth
{
	struct MoodInfo;

	/** @brief Interface for contacts announcing their current mood.
	 *
	 * This interface should be implemented by those contact list entries
	 * (ICLEntry objects) that support providing information about their
	 * current mood.
	 *
	 * @sa ICLEntry
	 * @sa IHaveContactActivity
	 * @sa IHaveContactTune
	 * @sa MoodInfo
	 */
	class IHaveContactMood
	{
	protected:
		Emitters::ContactMood MoodEmitter_;

		virtual ~IHaveContactMood () = default;
	public:
		Emitters::ContactMood& GetContactMoodEmitter () { return MoodEmitter_; }

		/** @brief Returns the user mood.
		 *
		 * What is returned when the contact is offline is undefined.
		 * It might be an empty mood, or it might be the last known
		 * one.
		 */
		virtual std::optional<MoodInfo> GetUserMood () const = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactMood,
		"org.LeechCraft.Azoth.IHaveContactMood/1.0")
