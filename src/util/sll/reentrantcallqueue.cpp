/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "reentrantcallqueue.h"
#include <QtDebug>
#include "exceptions.h"
#include "logging.h"
#include "util.h"

namespace LC::Util
{
	void ReentrantCallQueue::Execute (std::move_only_function<void ()> func, std::source_location loc)
	{
		Pending_.emplace_back (std::move (func), loc);
		if (std::exchange (IsRunning_, true))
			return;

		RunPending ();
	}

	DefaultScopeGuard ReentrantCallQueue::Hold ()
	{
		if (std::exchange (IsRunning_, true))
			return {};

		return DefaultScopeGuard { [this] { RunPending (); } };
	}

	void ReentrantCallQueue::RunPending ()
	{
		const auto guard = MakeScopeGuard ([this] { IsRunning_ = false; });
		while (!Pending_.empty ())
		{
			auto [next, nextLoc] = std::move (Pending_.front ());
			Pending_.pop_front ();
			try
			{
				next ();
			}
			catch (...)
			{
				LogAt (nextLoc).warning () << "unable to execute next step:" << DescribeCurrentException ();
			}
		}
	}
}
