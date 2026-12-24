/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contacttune.h>

namespace Media
{
	struct AudioInfo;
}

namespace LC
{
namespace Azoth
{
	/** @brief Interface for contacts announcing their current tune.
	 *
	 * This interface should be implemented by those contact list entries
	 * (ICLEntry objects) that support providing information about their
	 * current tune.
	 *
	 * @sa ICLEntry
	 * @sa IHaveContactActivity
	 * @sa IHaveContactMood
	 */
	class IHaveContactTune
	{
	protected:
		Emitters::ContactTune TuneEmitter_;

		virtual ~IHaveContactTune () = default;
	public:
		Emitters::ContactTune& GetContactTuneEmitter () { return TuneEmitter_; }

		/** @brief Returns the user tune.
		 *
		 * If the contact does not announce any tune, an empty
		 * `Media::AudioInfo` is returned.
		 *
		 * What is returned when the contact is offline is undefined.
		 * It might be an empty tune, or it might be the last known
		 * one.
		 */
		virtual Media::AudioInfo GetUserTune () const = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactTune,
		"org.LeechCraft.Azoth.IHaveContactTune/1.0")
