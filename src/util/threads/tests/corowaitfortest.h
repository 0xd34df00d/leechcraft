/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>

namespace LC::Util
{
	class CoroWaitForTest : public QObject
	{
		Q_OBJECT
	private slots:
		void testFinishedTaskYieldsResultRightAway ();
		void testTaskCompletingInTimeYieldsResult ();
		void testRunningOutOfTimeLeavesTaskAwaitable ();
		void testRunningOutOfTimeStopsAwaitingRightAway ();
		void testVoidTaskYieldsWhetherItCompleted ();
		void testFailedTaskRethrows ();

		void testLimitPassingAfterCompletionIsIgnored ();
		void testLimitPassingWhileResultIsTakenIsIgnored ();

		void testOtherAwaitersOfSharedTaskAreUnaffected ();
		void testRunningOutOfTimeWhileTaskResumesItsAwaiters ();

		void testCancelledCoroutineStopsAwaiting ();
		void testDeadCoroutineDoesNotTouchOperand ();

		void testOperandIsAwaitedAsGiven ();
		void testRunningOutOfTimeDestroysPendingAwaiter ();
		void testChannelIsAwaitable ();
		void testAwaiterIsResumedAsLvalue ();

		void testRandomWalks ();
	};
}
