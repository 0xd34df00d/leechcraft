/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QDateTime>
#include <QUrl>
#include <util/sll/irrelevant.h>
#include <util/sll/richtextstring.h>

namespace LC::Azoth
{
	/** @brief Describes contact location information.
	 *
	 * It is modeled after XMPP XEP-0080, so please refer to
	 * https://xmpp.org/extensions/xep-0080.html for more information.
	 *
	 * Every field is optional: an empty text, URL or `std::optional`
	 * means that this piece of information is not published. If nothing
	 * but the timestamp is set, no location is published at all.
	 */
	struct LocationInfo
	{
		/** @brief Horizontal GPS error in meters.
		 */
		std::optional<double> Accuracy_ {};

		/** @brief Altitude in meters above or below sea level.
		 */
		std::optional<double> Altitude_ {};

		/** @brief A named area such as a campus or neighborhood.
		 */
		Util::PlainTextString Area_ {};

		/** @brief GPS bearing in decimal degrees relative to true north.
		 *
		 * This is the direction in which the entity is heading to reach
		 * its next waypoint.
		 */
		std::optional<double> Bearing_ {};

		/** @brief A specific building on a street or in an area.
		 */
		Util::PlainTextString Building_ {};

		/** @brief The nation where the user is located.
		 */
		Util::PlainTextString Country_ {};

		/** @brief The ISO 3166 two-letter country code.
		 */
		Util::PlainTextString CountryCode_ {};

		/** @brief GPS datum.
		 */
		Util::PlainTextString Datum_ {};

		/** @brief A natural-language name for or description of the location.
		 */
		Util::PlainTextString Description_ {};

		/** @brief A particular floor in a building.
		 */
		Util::PlainTextString Floor_ {};

		/** @brief Latitude in decimal degrees North.
		 */
		std::optional<double> Latitude_ {};

		/** @brief A locality within the administrative region, such as a town or city.
		 */
		Util::PlainTextString Locality_ {};

		/** @brief Longitude in decimal degrees East.
		 */
		std::optional<double> Longitude_ {};

		/** @brief A code used for postal delivery.
		 */
		Util::PlainTextString PostalCode_ {};

		/** @brief An administrative region of the nation, such as a state or province.
		 */
		Util::PlainTextString Region_ {};

		/** @brief A particular room in a building.
		 */
		Util::PlainTextString Room_ {};

		/** @brief The speed at which the entity is moving, in meters per second.
		 */
		std::optional<double> Speed_ {};

		/** @brief A thoroughfare within the locality, or a crossing of two thoroughfares.
		 */
		Util::PlainTextString Street_ {};

		/** @brief Any other information about the location.
		 */
		Util::PlainTextString Text_ {};

		/** @brief The moment when the reading was taken.
		 *
		 * Locations differing only in this are equal.
		 */
		Util::Irrelevant<std::optional<QDateTime>> Timestamp_ {};

		/** @brief A URI or URL pointing to information about the location.
		 */
		QUrl Uri_ {};

		/** @brief Checks whether there is no location information.
		 *
		 * The timestamp alone does not count as such.
		 */
		bool IsEmpty () const { return *this == LocationInfo {}; }

		bool operator== (const LocationInfo&) const = default;
	};
}
