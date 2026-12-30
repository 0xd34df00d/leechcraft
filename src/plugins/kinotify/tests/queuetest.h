/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>

namespace LC::Kinotify
{
	class QueueTest : public QObject
	{
		Q_OBJECT
	public:
		static void initMain ();
	private slots:
		void initTestCase ();
		void cleanup ();

		void testShowsTheNextOneWhenTheDisplayedOneExpires ();
		void testReplacingTheDisplayedOneShowsTheReplacement ();
		void testReplacingTheDisplayedOneTwiceKeepsOnlyTheLatest ();
		void testReplacingAQueuedOneKeepsTheDisplayedOne ();
		void testRepeatingTheDisplayedOneUnchangedRestartsItsTimeout_data ();
		void testRepeatingTheDisplayedOneUnchangedRestartsItsTimeout ();
		void testRepeatingAClosingOneUnchangedShowsItAnew_data ();
		void testRepeatingAClosingOneUnchangedShowsItAnew ();
		void testClosingTheDisplayedOneShowsTheNextOne ();
		void testClosingAJustShownOneDropsIt ();
		void testClosingAQueuedOneKeepsTheDisplayedOne ();
		void testRepeatingAClosedOneShowsItAnew ();
		void testClosingWithoutAnIdKeepsTheOnesWithoutAnId ();
		void testClickedOneClosesAsDismissed ();
		void testActionOfAFadingOneIsTriggeredBeforeItCloses ();
		void testActionClosesItUnlessItKeepsIt ();
		void testOneClosedOnRequestClosesAsCancelled_data ();
		void testOneClosedOnRequestClosesAsCancelled ();
		void testReplacedOneClosesAsReplaced_data ();
		void testReplacedOneClosesAsReplaced ();
		void testOnesMergedIntoOnePopupCloseWithIt ();
		void testReplacingOneKeepsAnotherInTheSamePopupOpen_data ();
		void testReplacingOneKeepsAnotherInTheSamePopupOpen ();
		void testClosingOneKeepsAnotherInTheSamePopupOpen_data ();
		void testClosingOneKeepsAnotherInTheSamePopupOpen ();
		void testClickedOneClosedOnRequestClosesAsDismissed_data ();
		void testClickedOneClosedOnRequestClosesAsDismissed ();
		void testOneNotShownClosesTheOneItReplaces_data ();
		void testOneNotShownClosesTheOneItReplaces ();
		void testOneNotShownKeepsAnotherInThePopupOfTheOneItReplaces ();
		void testOneNotShownIsNotHeld ();
		void testReleaseDropsAllNotifications ();
	};
}
