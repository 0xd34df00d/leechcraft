/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contacttune.h>

class QString;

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
	 * Different variants of an entry (as per `ICLEntry::Variants()`) can
	 * have different tunes, so the exact variant is specified both when
	 * announcing the tune change via `Emitters::ContactTune::tuneChanged()`
	 * and when retrieving the tune via `GetUserTune()`.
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

		/** @brief Returns the user tune for the given \em variant.
		 *
		 * If the contact does not announce any tune on this \em variant,
		 * an empty Media::AudioInfo structure is returned.
		 *
		 * @param[in] variant The variant to query
		 * @return The information about the tune of the given
		 * \em variant.
		 */
		virtual Media::AudioInfo GetUserTune (const QString& variant) const = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactTune,
		"org.LeechCraft.Azoth.IHaveContactTune/1.0")
