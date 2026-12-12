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
#include "util.h"

namespace LC::Util
{
	/** @brief A queue of work items to make potentially reentrant code executing in order.
	 */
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

		/** @brief Submits `func` for execution on the calling thread.
		 *
		 * The outermost `Execute()` runs `func`s in submission order
		 * until all have finished. A nested `Execute()` on teh same
		 * instance returns before its callback begins. If a callback
		 * throws, its exception is logged and execution continues with
		 * the next callback.
		 *
		 * Call `Execute()` on a given instance from a single thread.
		 * The instance must remain alive until the outermost call
		 * returns. Any objects captured by `func` must remain valid,
		 * hence `func` must tolerate outliving the stack frame it was
		 * created in. In particular, don't capture function-locals by
		 * reference.
		 *
		 * @param[in] func The function to execute.
		 */
		void Execute (std::move_only_function<void ()> func, std::source_location = std::source_location::current ());

		/** @brief Postpones the callbacks submitted while the returned guard is alive.
		 *
		 * Until the guard is destroyed, `Execute()` returns before its
		 * callback begins, as a nested `Execute()` does. Destroying the
		 * guard runs the postponed callbacks in submission order. If the
		 * guard is obtained inside a callback or while another guard is
		 * alive, the outermost `Execute()` or guard runs them instead.
		 *
		 * Destroy the guard on the thread `Execute()` is called on, and
		 * before the instance.
		 */
		[[nodiscard]] DefaultScopeGuard Hold ();
	private:
		void RunPending ();
	};
}
