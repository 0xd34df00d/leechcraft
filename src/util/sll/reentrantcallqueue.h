/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <deque>
#include <source_location>
#include <util/compat/functional.h>
#include "sllconfig.h"

namespace LC::Util
{
	class UTIL_SLL_API ReentrantCallQueue final
	{
		std::deque<std::pair<std::move_only_function<void ()>, std::source_location>> Pending_;
		bool IsRunning_ = false;
	public:
		ReentrantCallQueue () = default;
		~ReentrantCallQueue () = default;

		ReentrantCallQueue (const ReentrantCallQueue&) = delete;
		ReentrantCallQueue& operator= (const ReentrantCallQueue&) = delete;
		ReentrantCallQueue (ReentrantCallQueue&&) = delete;
		ReentrantCallQueue& operator= (ReentrantCallQueue&&) = delete;

		void Execute (std::move_only_function<void ()> func, std::source_location = std::source_location::current ());
	};
}
