/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QString>
#include <util/sll/richtextstring.h>
#include <util/sll/typelist.h>
#include <interfaces/azoth/activityinfo.h>
#include <interfaces/azoth/iclentry.h>

namespace LC::Azoth::Notifications
{
	struct IncomingMessage
	{
		ICLEntry& Actor_;

		Util::PlainTextString Message_;

		enum class Kind
		{
			Chat,
			Muc,
			MucHighlight,
		} Kind_;
	};

	struct AuthRequest
	{
		Util::PlainTextString Message_;
	};

	struct TheirSubscription
	{
		Util::PlainTextString Message_;

		enum class Kind
		{
			Subscribed,
			Unsubscribed,
		} Kind_;
	};

	struct OurSubscription
	{
		Util::PlainTextString Message_;

		enum class Kind
		{
			Granted,
			Cancelled,
		} Kind_;
	};

	struct AttentionRequest
	{
		Util::PlainTextString Message_;
	};

	struct LocationUpdate
	{
		struct GeoPos { double Lon_, Lat_; };
		std::optional<GeoPos> GeoPos_ {};

		std::optional<Util::PlainTextString> Country_ {};
		std::optional<Util::PlainTextString> Region_ {};
		std::optional<Util::PlainTextString> Locality_ {};

		std::optional<Util::PlainTextString> Description_ {};
		std::optional<Util::PlainTextString> Text_ {};
	};
	struct LocationClear {};
	using LocationChange = std::variant<LocationClear, LocationUpdate>;

	struct StatusChange
	{
		QString Variant_;
		Util::PlainTextString Message_;
		State State_;
	};

	template<typename T>
	struct PepUpdate
	{
		T Info_;
	};
	template<typename>
	struct PepClear {};
	template<typename T>
	using PepChange = std::variant<PepClear<T>, PepUpdate<T>>;

	using ActivityClear = PepClear<ActivityInfo>;
	using ActivityUpdate = PepUpdate<ActivityInfo>;
	using ActivityChange = PepChange<ActivityInfo>;

	struct Typing {};

	using AllEvents = Util::Typelist<
			IncomingMessage,
			AuthRequest,
			TheirSubscription,
			OurSubscription,
			AttentionRequest,
			LocationChange,
			StatusChange,
			ActivityChange,
			Typing
		>;

	template<typename Event>
	concept KnownEvent = Util::HasType<Event> (AllEvents {});
}
