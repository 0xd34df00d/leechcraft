/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/azoth/emitters/contactlocation.h>

namespace LC::Azoth
{
	struct LocationInfo;

	/** @brief Interface for contacts announcing their current location.
	 *
	 * This interface should be implemented by those contact list entries
	 * (`ICLEntry` objects) that support providing information about their
	 * current location.
	 *
	 * @sa ICLEntry
	 * @sa IHaveContactActivity
	 * @sa IHaveContactMood
	 * @sa IHaveContactTune
	 * @sa LocationInfo
	 */
	class IHaveContactLocation
	{
	protected:
		Emitters::ContactLocation LocationEmitter_;

		virtual ~IHaveContactLocation () = default;
	public:
		Emitters::ContactLocation& GetContactLocationEmitter () { return LocationEmitter_; }

		/** @brief Returns the user location.
		 *
		 * What is returned when the contact is offline is undefined.
		 * It might be an empty location, or it might be the last known
		 * one.
		 */
		virtual std::optional<LocationInfo> GetUserLocation () const = 0;
	};
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveContactLocation,
		"org.LeechCraft.Azoth.IHaveContactLocation/1.0")
