/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#ifndef PLUGINS_AZOTH_INTERFACES_ISUPPORTGEOLOCATION_H
#define PLUGINS_AZOTH_INTERFACES_ISUPPORTGEOLOCATION_H
#include <QObject>

namespace LC
{
namespace Azoth
{
	struct LocationInfo;

	/** @brief Interface for accounts supporting geolocation data.
	 *
	 * This interface can be implemented by account objects to advertise
	 * the support for publishing the current user geolocation data.
	 *
	 * The geolocation concept in Azoth is based on the XMPP XEP-0080:
	 * User Location (http://xmpp.org/extensions/xep-0080.html).
	 *
	 * @sa IAccount
	 * @sa IHaveContactLocation
	 * @sa LocationInfo
	 */
	class ISupportGeolocation
	{
	public:
		virtual ~ISupportGeolocation () {}

		/** @brief Publishes the given geolocation info.
		 *
		 * If the info is empty as per `LocationInfo::IsEmpty()`,
		 * geolocation info publishing should be effectively canceled.
		 *
		 * @param[in] info The geolocation info to publish.
		 */
		virtual void SetGeolocationInfo (const LocationInfo& info) = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::ISupportGeolocation,
		"org.Deviant.LeechCraft.Azoth.ISupportGeolocation/1.0")

#endif
