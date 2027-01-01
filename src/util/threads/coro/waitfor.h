/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <QTimer>
#include "extensions/context.h"
#include "extensions/threadsafety.h"

namespace LC::Util
{
	namespace detail
	{
		template<typename T>
		concept IsThreadSafeTask = IsThreadSafe<typename std::remove_cvref_t<T>::promise_type>;

		template<typename T>
		concept IsBorrowedAwaiter = std::is_lvalue_reference_v<decltype (Awaiter (std::declval<T> ()))>;

		template<typename T>
		class WaitForAwaiter
		{
			using Awaiter_t = std::remove_cvref_t<decltype (Awaiter (std::declval<T> ()))>;

			T Awaitable_;
			std::unique_ptr<Awaiter_t> Awaiter_;
			QTimer Limit_;
			bool OutOfTime_ = false;
		public:
			WaitForAwaiter (T&& awaitable, std::chrono::milliseconds limit)
			: Awaitable_ { std::forward<T> (awaitable) }
			{
				Limit_.setSingleShot (true);
				Limit_.setInterval (limit);
			}

			bool await_ready ()
			{
				Awaiter_.reset (new Awaiter_t (Awaiter (std::forward<T> (Awaitable_))));
				return Awaiter_->await_ready ();
			}

			decltype (auto) await_suspend (auto handle)
			{
				Limit_.callOnTimeout (&Limit_,
						[this, handle]
						{
							OutOfTime_ = true;
							handle.resume ();
						});
				Limit_.start ();
				return Awaiter_->await_suspend (handle);
			}

			auto await_resume ()
			{
				Limit_.stop ();
				if (OutOfTime_)
					Awaiter_.reset ();

				using Result = std::remove_cvref_t<decltype (Awaiter_->await_resume ())>;
				if constexpr (std::is_void_v<Result>)
				{
					if (Awaiter_)
						Awaiter_->await_resume ();
					return Awaiter_ != nullptr;
				}
				else
					return Awaiter_ ?
							std::optional<Result> { Awaiter_->await_resume () } :
							std::nullopt;
			}
		};
	}

	/** @brief Awaits `awaitable` for at most `limit`.
	 *
	 * `co_await WaitFor (awaitable, limit)` awaits `awaitable` the way
	 * `co_await awaitable` does, and abandons it once `limit` has passed.
	 *
	 * It yields:
	 * - `std::optional<R>` where `co_await awaitable` yields an `R`: the
	 *   result if it arrives in time, `std::nullopt` otherwise;
	 * - `bool` where it yields nothing: whether it completed in time.
	 *
	 * An exception that `co_await awaitable` ends with is rethrown.
	 *
	 * Value categories are preserved: an lvalue or an rvalue `awaitable`s
	 * are awaited the same as in plain `co_await` expression.
	 *
	 * The contract:
	 * - *Abandoning.* Running out of time does to `awaitable` what the
	 *   cancellation of a coroutine awaiting it does, and nothing more: no
	 *   result is taken from it. A task, in particular, keeps running and
	 *   may be awaited again, with a limit or without one.
	 * - *Threads.* Running out of time resumes the coroutine on the thread
	 *   it suspended on, from its event loop. The tasks with
	 *   ThreadSafetyExtension, which may complete on another thread, are
	 *   rejected at compile-time.
	 * - *Cancellation.* A cancelled coroutine abandons `awaitable` likewise.
	 * - *Operand.* An lvalue `awaitable` shall hand out a new awaiter per
	 *   `co_await`, as a task or a channel does. An awaiter object itself
	 *   is accepted as an rvalue only, since abandoning destroys it.
	 */
	template<typename T>
		requires (!detail::IsThreadSafeTask<T> && !detail::IsBorrowedAwaiter<T>)
	[[nodiscard]] detail::WaitForAwaiter<T> WaitFor (T&& awaitable, std::chrono::milliseconds limit)
	{
		return { std::forward<T> (awaitable), limit };
	}
}
