/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "userlocation.h"
#include <array>
#include <cmath>
#include <variant>
#include <QUrl>
#include <QDateTime>
#include <QDomElement>
#include <QXmppElement.h>
#include <util/sll/qtutil.h>
#include <util/sll/visitor.h>

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	const QString NsLocationNode = "http://jabber.org/protocol/geoloc";

	QString UserLocation::GetNodeString ()
	{
		return NsLocationNode;
	}

	namespace
	{
		using Field = std::variant<
				std::optional<double> LocationInfo::*,
				Util::PlainTextString LocationInfo::*,
				Util::Irrelevant<std::optional<QDateTime>> LocationInfo::*,
				QUrl LocationInfo::*
			>;

		const std::array<std::pair<QString, Field>, 21> FieldsInSchemaOrder
		{{
			{ "accuracy"_qs, &LocationInfo::Accuracy_ },
			{ "alt"_qs, &LocationInfo::Altitude_ },
			{ "area"_qs, &LocationInfo::Area_ },
			{ "bearing"_qs, &LocationInfo::Bearing_ },
			{ "building"_qs, &LocationInfo::Building_ },
			{ "country"_qs, &LocationInfo::Country_ },
			{ "countrycode"_qs, &LocationInfo::CountryCode_ },
			{ "datum"_qs, &LocationInfo::Datum_ },
			{ "description"_qs, &LocationInfo::Description_ },
			{ "floor"_qs, &LocationInfo::Floor_ },
			{ "lat"_qs, &LocationInfo::Latitude_ },
			{ "locality"_qs, &LocationInfo::Locality_ },
			{ "lon"_qs, &LocationInfo::Longitude_ },
			{ "postalcode"_qs, &LocationInfo::PostalCode_ },
			{ "region"_qs, &LocationInfo::Region_ },
			{ "room"_qs, &LocationInfo::Room_ },
			{ "speed"_qs, &LocationInfo::Speed_ },
			{ "street"_qs, &LocationInfo::Street_ },
			{ "text"_qs, &LocationInfo::Text_ },
			{ "timestamp"_qs, &LocationInfo::Timestamp_ },
			{ "uri"_qs, &LocationInfo::Uri_ },
		}};

		QString ToText (const std::optional<double>& value)
		{
			return value ? QString::number (*value, 'g', QLocale::FloatingPointShortest) : QString {};
		}

		QString ToText (const Util::PlainTextString& value)
		{
			return value.GetPlainText ();
		}

		QString ToText (const std::optional<QDateTime>& value)
		{
			return value ? value->toString (Qt::ISODate) : QString {};
		}

		QString ToText (const QUrl& value)
		{
			return value.toString (QUrl::FullyEncoded);
		}

		void SetFromText (std::optional<double>& field, const QString& text)
		{
			bool ok = false;
			if (const auto value = text.toDouble (&ok);
				ok && std::isfinite (value))
				field = value;
		}

		void SetFromText (Util::PlainTextString& field, const QString& text)
		{
			field = Util::PlainTextString { text };
		}

		void SetFromText (std::optional<QDateTime>& field, const QString& text)
		{
			if (const auto& dateTime = QDateTime::fromString (text, Qt::ISODate);
				dateTime.isValid ())
				field = dateTime;
		}

		void SetFromText (QUrl& field, const QString& text)
		{
			field = QUrl::fromEncoded (text.toUtf8 ());
		}

		template<typename T>
		QString ToText (const Util::Irrelevant<T>& value)
		{
			return ToText (value.Value_);
		}

		template<typename T>
		void SetFromText (Util::Irrelevant<T>& field, const QString& text)
		{
			SetFromText (field.Value_, text);
		}
	}

	QXmppElement UserLocation::ToXML () const
	{
		QXmppElement geoloc;
		geoloc.setTagName ("geoloc");
		geoloc.setAttribute ("xmlns", NsLocationNode);

		if (Info_)
			for (const auto& [name, field] : FieldsInSchemaOrder)
				if (const auto& text = Util::Visit (field, [this] (auto member) { return ToText (*Info_.*member); });
					!text.isEmpty ())
				{
					QXmppElement elem;
					elem.setTagName (name);
					elem.setValue (text);
					geoloc.appendChild (elem);
				}

		QXmppElement result;
		result.setTagName ("item");
		result.appendChild (geoloc);
		return result;
	}

	void UserLocation::Parse (const QDomElement& elem)
	{
		Info_.reset ();

		const QDomElement& geolocElem = elem.firstChildElement ("geoloc");
		if (geolocElem.namespaceURI () != NsLocationNode)
			return;

		LocationInfo info;
		for (const auto& [name, field] : FieldsInSchemaOrder)
			if (const auto& child = geolocElem.firstChildElement (name);
				!child.isNull ())
				Util::Visit (field, [&] (auto member) { SetFromText (info.*member, child.text ()); });

		if (!info.IsEmpty ())
			Info_ = info;
	}

	QString UserLocation::Node () const
	{
		return GetNodeString ();
	}

	PEPEventBase* UserLocation::Clone () const
	{
		return new UserLocation (*this);
	}

	std::optional<LocationInfo> UserLocation::GetInfo () const
	{
		return Info_;
	}

	void UserLocation::SetInfo (const LocationInfo& info)
	{
		Info_ = info.IsEmpty () ? std::nullopt : std::optional { info };
	}
}
}
}
