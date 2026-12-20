/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contactlocation.h>
#include "isupportgeolocation.h"

namespace LC::Azoth
{
	/** @brief Interface for contacts announcing their current location.
	 *
	 * This interface should be implemented by those contact list entries
	 * (`ICLEntry` objects) that support providing information about their
	 * current location.
	 *
	 * Different variants of an entry (as per `ICLEntry::Variants()`) can
	 * have different locations, so the exact variant is specified both when
	 * announcing the location change via `Emitters::ContactLocation::locationChanged()`
	 * and when retrieving the location via `GetUserLocation()`.
	 *
	 * @sa ICLEntry
	 * @sa IHaveContactActivity
	 * @sa IHaveContactMood
	 * @sa IHaveContactTune
	 * @sa GeolocationInfo_t
	 */
	class IHaveContactLocation
	{
	protected:
		Emitters::ContactLocation LocationEmitter_;

		virtual ~IHaveContactLocation () = default;
	public:
		Emitters::ContactLocation& GetContactLocationEmitter () { return LocationEmitter_; }

		/** @brief Returns the user location at the given `variant`.
		 *
		 * If the contact does not announce any location at this `variant`,
		 * an empty map is returned.
		 */
		virtual GeolocationInfo_t GetUserLocation (const QString& variant) const = 0;
	};
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactLocation,
		"org.LeechCraft.Azoth.IHaveContactLocation/1.0")
