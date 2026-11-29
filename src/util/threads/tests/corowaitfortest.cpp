/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "corowaitfortest.h"
#include <chrono>
#include <coroutine>
#include <optional>
#include <stdexcept>
#include <utility>
#include <QTest>
#include <util/sll/qtutil.h>
#include <util/sll/void.h>
#include "coro.h"
#include "coro/channel.h"
#include "coro/threadsafety.h"
#include "coro/waitfor.h"

QTEST_GUILESS_MAIN (LC::Util::CoroWaitForTest)

namespace LC::Util
{
	namespace
	{
		using namespace std::chrono_literals;

		constexpr std::chrono::milliseconds ShortLimit = 20ms;
		constexpr std::chrono::milliseconds LongLimit = 1h;

		template<typename T>
		concept AcceptedByWaitFor = requires (T task) { WaitFor (task, LongLimit); };

		template<typename T>
		concept AcceptedByWaitForAsRvalue = requires (T awaitable) { WaitFor (std::move (awaitable), LongLimit); };

		static_assert (AcceptedByWaitFor<Task<int>>);
		static_assert (!AcceptedByWaitFor<ThreadSafeTask<int>>);

		static_assert (AcceptedByWaitFor<Channel<Void>>);
		static_assert (!AcceptedByWaitFor<decltype (std::declval<Channel<Void>&> ().Receive ())>);
		static_assert (!AcceptedByWaitFor<decltype (std::declval<Task<int>&> ().operator co_await ())>);
		static_assert (!AcceptedByWaitFor<std::suspend_never>);
		static_assert (AcceptedByWaitForAsRvalue<std::suspend_never>);

		using Gate = Channel<Void>;

		void Open (Gate& gate)
		{
			gate.Send (Void {});
		}

		template<template<typename> typename... Extensions>
		Task<int, Extensions...> Gated (Gate& gate, int value)
		{
			co_await gate;
			co_return value;
		}

		Task<void> GatedVoid (Gate& gate)
		{
			co_await gate;
		}

		Task<int> GatedFailure (Gate& gate)
		{
			co_await gate;
			throw std::runtime_error { "failed" };
		}

		QString Describe (const std::optional<int>& result)
		{
			return result ? QString::number (*result) : "nothing"_qs;
		}

		template<template<typename> typename... Extensions>
		Task<void> Waiter (Task<int, Extensions...> task, std::chrono::milliseconds limit, QStringList& log)
		{
			log << Describe (co_await WaitFor (task, limit));
		}

		Task<void> VoidWaiter (Task<void> task, std::chrono::milliseconds limit, QStringList& log)
		{
			log << (co_await WaitFor (task, limit) ? "done"_qs : "not yet"_qs);
		}

		Task<void> WaiterAwaitingInSameExpression (Task<int> task, QStringList& log)
		{
			const std::pair results { co_await WaitFor (task, ShortLimit), co_await task };
			log << Describe (results.first) << QString::number (results.second);
		}

		Task<void> CatchingWaiter (Task<int> task, QStringList& log)
		{
			try
			{
				log << Describe (co_await WaitFor (task, LongLimit));
			}
			catch (const std::runtime_error& e)
			{
				log << QString::fromUtf8 (e.what ());
			}
		}

		ContextTask<void> CancellableWaiter (CoroContext& context, Task<int> task, QStringList& log)
		{
			co_await AddContext { context };
			log << Describe (co_await WaitFor (task, ShortLimit));
		}

		Task<void> PlainAwaiter (SharedTask<int> task, QStringList& log)
		{
			log << QString::number (co_await task);
		}

		Task<void> WaiterAwaitingMoreInSameExpression (Task<int> task, Gate& more, QStringList& log)
		{
			const std::pair results { co_await WaitFor (task, ShortLimit), co_await more };
			log << Describe (results.first) << (results.second ? "more"_qs : "no more"_qs);
		}

		struct ValueCategoryProbe
		{
			QStringList& Log_;

			std::suspend_never operator co_await () &
			{
				Log_ << "lvalue"_qs;
				return {};
			}

			std::suspend_never operator co_await () &&
			{
				Log_ << "rvalue"_qs;
				return {};
			}
		};

		struct NeverCompleting
		{
			QStringList& Log_;

			struct Awaiter
			{
				QStringList& Log_;

				explicit Awaiter (QStringList& log)
				: Log_ { log }
				{
				}

				Awaiter (const Awaiter&) = delete;
				Awaiter& operator= (const Awaiter&) = delete;

				~Awaiter ()
				{
					Log_ << "awaiter destroyed"_qs;
				}

				bool await_ready () const noexcept
				{
					return false;
				}

				void await_suspend (std::coroutine_handle<>)
				{
					Log_ << "suspended"_qs;
				}

				void await_resume ()
				{
					Log_ << "resumed"_qs;
				}
			};

			Awaiter operator co_await () const
			{
				return Awaiter { Log_ };
			}
		};

		struct SpinningLoopOnResume
		{
			struct Awaiter
			{
				QObject Context_ {};

				bool await_ready () const noexcept
				{
					return false;
				}

				void await_suspend (std::coroutine_handle<> handle)
				{
					QMetaObject::invokeMethod (&Context_, handle, Qt::QueuedConnection);
				}

				int await_resume ()
				{
					QTest::qWait (3 * ShortLimit);
					return 42;
				}
			};

			Awaiter operator co_await () const
			{
				return {};
			}
		};

		struct ResumedAsLvalueOnly
		{
			struct Awaiter
			{
				bool await_ready () const noexcept
				{
					return true;
				}

				void await_suspend (std::coroutine_handle<>) const noexcept
				{
				}

				int await_resume () &
				{
					return 42;
				}
			};

			Awaiter operator co_await () const
			{
				return {};
			}
		};

		ContextTask<void> DeadWaiter (CoroContext& context, Gate& parkedOn, QStringList& log)
		{
			co_await AddContext { context };
			try
			{
				co_await parkedOn;
			}
			catch (const ContextDeadException&)
			{
			}

			ValueCategoryProbe probe { log };
			try
			{
				co_await WaitFor (probe, LongLimit);
			}
			catch (const ContextDeadException&)
			{
				log << "dead"_qs;
			}
		}

		Task<void> AwaiterSpinningEventLoop (SharedTask<int> task, QStringList& log)
		{
			co_await task;
			QTest::qWait (3 * ShortLimit);
			log << "spun the loop"_qs;
		}
	}

	void CoroWaitForTest::testFinishedTaskYieldsResultRightAway ()
	{
		QStringList log;
		Waiter ([] -> Task<int> { co_return 42; } (), LongLimit, log);
		QCOMPARE (log, (QStringList { "42" }));
	}

	void CoroWaitForTest::testTaskCompletingInTimeYieldsResult ()
	{
		Gate gate;
		QStringList log;
		Waiter (Gated<ContextExtension> (gate, 42), LongLimit, log);
		QVERIFY (log.isEmpty ());

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "42" }));
	}

	void CoroWaitForTest::testRunningOutOfTimeLeavesTaskAwaitable ()
	{
		Gate gate;
		QStringList log;
		const auto task = Gated<> (gate, 42);
		Waiter (task, ShortLimit, log);
		QTRY_COMPARE (log, (QStringList { "nothing" }));

		Waiter (task, LongLimit, log);
		Open (gate);
		QTRY_COMPARE (log, (QStringList { "nothing", "42" }));
	}

	void CoroWaitForTest::testRunningOutOfTimeStopsAwaitingRightAway ()
	{
		Gate gate;
		QStringList log;
		WaiterAwaitingInSameExpression (Gated<> (gate, 42), log);
		QTest::qWait (3 * ShortLimit);
		QVERIFY (log.isEmpty ());

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "nothing", "42" }));
	}

	void CoroWaitForTest::testVoidTaskYieldsWhetherItCompleted ()
	{
		Gate gate;
		QStringList log;
		const auto task = GatedVoid (gate);
		VoidWaiter (task, ShortLimit, log);
		QTRY_COMPARE (log, (QStringList { "not yet" }));

		VoidWaiter (task, LongLimit, log);
		Open (gate);
		QTRY_COMPARE (log, (QStringList { "not yet", "done" }));
	}

	void CoroWaitForTest::testFailedTaskRethrows ()
	{
		Gate gate;
		QStringList log;
		CatchingWaiter (GatedFailure (gate), log);

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "failed" }));
	}

	void CoroWaitForTest::testLimitPassingAfterCompletionIsIgnored ()
	{
		Gate gate;
		Gate more;
		QStringList log;
		WaiterAwaitingMoreInSameExpression (Gated<> (gate, 42), more, log);

		Open (gate);
		QTest::qWait (3 * ShortLimit);
		QVERIFY (log.isEmpty ());

		Open (more);
		QTRY_COMPARE (log, (QStringList { "42", "more" }));
	}

	void CoroWaitForTest::testLimitPassingWhileResultIsTakenIsIgnored ()
	{
		QStringList log;
		[] (QStringList& log) -> Task<void>
		{
			log << Describe (co_await WaitFor (SpinningLoopOnResume {}, ShortLimit));
		} (log);
		QTRY_COMPARE (log, (QStringList { "42" }));
	}

	void CoroWaitForTest::testOtherAwaitersOfSharedTaskAreUnaffected ()
	{
		Gate gate;
		QStringList log;
		const auto task = Gated<SharedTaskExtension> (gate, 42);
		PlainAwaiter (task, log);
		Waiter (task, ShortLimit, log);
		QTRY_COMPARE (log, (QStringList { "nothing" }));

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "nothing", "42" }));
	}

	void CoroWaitForTest::testRunningOutOfTimeWhileTaskResumesItsAwaiters ()
	{
		Gate gate;
		QStringList log;
		const auto task = Gated<SharedTaskExtension> (gate, 42);
		AwaiterSpinningEventLoop (task, log);
		Waiter (task, ShortLimit / 2, log);

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "nothing", "spun the loop" }));

		Waiter (task, LongLimit, log);
		QCOMPARE (log, (QStringList { "nothing", "spun the loop", "42" }));
	}

	void CoroWaitForTest::testCancelledCoroutineStopsAwaiting ()
	{
		Gate gate;
		QStringList log;
		const auto task = Gated<> (gate, 42);
		{
			CoroContext context;
			CancellableWaiter (context, task, log);
		}
		QTest::qWait (3 * ShortLimit);
		QVERIFY (log.isEmpty ());

		Waiter (task, LongLimit, log);
		Open (gate);
		QTRY_COMPARE (log, (QStringList { "42" }));
	}

	void CoroWaitForTest::testDeadCoroutineDoesNotTouchOperand ()
	{
		Gate gate;
		QStringList log;
		{
			CoroContext context;
			DeadWaiter (context, gate, log);
		}
		QCOMPARE (log, (QStringList { "dead" }));
	}

	void CoroWaitForTest::testOperandIsAwaitedAsGiven ()
	{
		QStringList log;
		[] (QStringList& log) -> Task<void>
		{
			ValueCategoryProbe probe { log };
			co_await WaitFor (probe, LongLimit);
			co_await WaitFor (std::move (probe), LongLimit);
		} (log);
		QCOMPARE (log, (QStringList { "lvalue", "rvalue" }));
	}

	void CoroWaitForTest::testRunningOutOfTimeDestroysPendingAwaiter ()
	{
		QStringList log;
		[] (QStringList& log) -> Task<void>
		{
			const bool completed = co_await WaitFor (NeverCompleting { log }, ShortLimit);
			log << (completed ? "completed"_qs : "out of time"_qs);
		} (log);
		QTRY_COMPARE (log, (QStringList { "suspended", "awaiter destroyed", "out of time" }));
	}

	void CoroWaitForTest::testChannelIsAwaitable ()
	{
		Gate gate;
		QStringList log;
		[] (Gate& gate, QStringList& log) -> Task<void>
		{
			log << (co_await WaitFor (gate, ShortLimit) ? "received"_qs : "nothing"_qs);
			log << (co_await WaitFor (gate, LongLimit) ? "received"_qs : "nothing"_qs);
		} (gate, log);
		QTRY_COMPARE (log, (QStringList { "nothing" }));

		Open (gate);
		QTRY_COMPARE (log, (QStringList { "nothing", "received" }));
	}

	void CoroWaitForTest::testAwaiterIsResumedAsLvalue ()
	{
		QStringList log;
		[] (QStringList& log) -> Task<void>
		{
			log << Describe (co_await WaitFor (ResumedAsLvalueOnly {}, LongLimit));
		} (log);
		QCOMPARE (log, (QStringList { "42" }));
	}
}
