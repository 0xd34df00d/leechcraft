/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "logind.h"
#include <chrono>
#include <utility>
#include <QtDebug>
#include <util/sll/qtutil.h>
#include "platform/dbus/endpoints.h"

namespace LC::Liznoo::Events
{
	namespace
	{
		constexpr std::chrono::milliseconds SleepPreparationTime { 1000 };
	}

	const DBusPlatformBase::Config Logind::Config
	{
		.Service = "org.freedesktop.login1"_qs,
		.Path = "/org/freedesktop/login1"_qs,
		.PowerEventsSignals = { "\"PrepareForSleep\""_qs },
	};

	Logind::Logind (bool available, QObject *parent)
	: DBusPlatform { available, parent }
	, Logind_ { DBus::GetLogindEndpoint () }
	{
		if (!available)
			return;

		IsAvailable_ = Logind_.Connect ("PrepareForSleep"_qs,
				[this] (bool goingDown)
				{
					if (goingDown)
						PrepareForSleep ();
					else
					{
						NotifyWokeUp ();
						TakeSleepDelayLock ();
					}
				});
		if (IsAvailable_)
			TakeSleepDelayLock ();
	}

	Util::ContextTask<void> Logind::TakeSleepDelayLock ()
	{
		co_await Util::AddContext { CoroContext_ };
		const auto eitherLock = co_await Logind_.Call<QDBusUnixFileDescriptor> ("Inhibit"_qs,
				"sleep"_qs,
				"LeechCraft"_qs,
				tr ("Preparing LeechCraft for going to sleep..."),
				"delay"_qs);
		SleepDelayLock_ = co_await Util::WithHandler (eitherLock,
				[] (const QDBusError& err) { qWarning () << "unable to take the sleep delay lock:" << err; });
	}

	Util::ContextTask<void> Logind::PrepareForSleep ()
	{
		co_await Util::AddContext { CoroContext_ };
		auto lock = std::exchange (SleepDelayLock_, {});
		NotifyGonnaSleep (SleepPreparationTime.count ());
		co_await SleepPreparationTime;
		lock = {};
	}
}
