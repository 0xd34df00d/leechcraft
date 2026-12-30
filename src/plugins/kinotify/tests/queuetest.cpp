/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "queuetest.h"
#include <optional>
#include <QApplication>
#include <QElapsedTimer>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <util/sll/qtutil.h>
#include <util/xpc/util.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/notificationclose.h>
#include "../kinotify.h"
#include "../kinotifywidget.h"
#include "../xmlsettingsmanager.h"

QTEST_MAIN (LC::Kinotify::QueueTest)

namespace LC::Kinotify
{
	namespace
	{
		bool IsFullScreen = false;
	}

	// platform mock
	bool IsCurrentWindowFullScreen ()
	{
		return IsFullScreen;
	}

	namespace
	{
		QtMessageHandler PrevHandler = nullptr;

		void DropOffscreenUnsupportedNoise (QtMsgType type, const QMessageLogContext& context, const QString& message)
		{
			if (!message.startsWith ("This plugin does not support"_ql))
				PrevHandler (type, context, message);
		}

		const auto A = "A"_qs;
		const auto A2 = "A2"_qs;
		const auto A3 = "A3"_qs;
		const auto B = "B"_qs;
		const auto B2 = "B2"_qs;

		QString MakeTestId (const QString& id)
		{
			return "org.LeechCraft.Kinotify.Test/"_qs + id;
		}

		Entity MakeTestNotification (const QString& id, const QString& body)
		{
			auto e = Util::MakeNotification ("Kinotify"_qs, Util::PlainTextString { body }, Priority::Info);
			e.Additional_ [EF::NotificationId] = MakeTestId (id);
			e.Additional_ [EF::NotificationTimeout] = 50;
			// avoid depending on the icon theme manager and (transitively) the core proxy
			e.Additional_ [EF::NotificationPixmap] = QVariant::fromValue (QPixmap { 1, 1 });
			return e;
		}

		Entity MakeLastingNotification (const QString& id, const QString& body)
		{
			auto e = MakeTestNotification (id, body);
			e.Additional_ [EF::NotificationTimeout] = 60'000;
			return e;
		}

		Entity MakeTestClose (const QString& id)
		{
			return Util::MakeNotificationClose (MakeTestId (id));
		}

		using enum Util::NotificationCloseReason;

		using Closes_t = QList<Util::NotificationCloseReason>;

		struct CloseWatcher
		{
			QObject Context_;
			Closes_t Closes_;

			Entity Watch (Entity notification)
			{
				Util::WatchNotificationClose (notification, &Context_,
						[this] (Util::NotificationCloseReason reason) { Closes_ << reason; });
				return notification;
			}
		};

		void AddRepeatedNotifications ()
		{
			QTest::addColumn<Entity> ("notification");

			const auto& withId = MakeTestNotification ("a"_qs, A);
			QTest::newRow ("with an ID") << withId;

			auto withoutId = withId;
			withoutId.Additional_.remove (EF::NotificationId);
			QTest::newRow ("without an ID") << withoutId;
		}

		QList<KinotifyWidget*> Notifications ()
		{
			QList<KinotifyWidget*> result;
			for (const auto widget : QApplication::topLevelWidgets ())
				if (const auto notification = qobject_cast<KinotifyWidget*> (widget))
					result << notification;
			return result;
		}

		QStringList Bodies (const QList<KinotifyWidget*>& notifications)
		{
			QStringList result;
			for (const auto notification : notifications)
				result << notification->GetBody ().ToHtml ();
			result.sort ();
			return result;
		}

		QStringList Alive ()
		{
			return Bodies (Notifications ());
		}

		QStringList Shown ()
		{
			auto notifications = Notifications ();
			notifications.removeIf ([] (const KinotifyWidget *notification) { return !notification->isVisible (); });
			return Bodies (notifications);
		}
	}

	void QueueTest::initMain ()
	{
		qputenv ("QT_QPA_PLATFORM", "offscreen");
		QStandardPaths::setTestModeEnabled (true);
	}

	void QueueTest::initTestCase ()
	{
		PrevHandler = qInstallMessageHandler (DropOffscreenUnsupportedNoise);
		// avoid depending on the root windows manager
		XmlSettingsManager::Instance ().setProperty ("FollowMouse", true);
		XmlSettingsManager::Instance ().setProperty ("RespectFullscreen", true);
	}

	void QueueTest::cleanup ()
	{
		IsFullScreen = false;
		qDeleteAll (Notifications ());
	}

	void QueueTest::testShowsTheNextOneWhenTheDisplayedOneExpires ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("b"_qs, B));
		QCOMPARE (Alive (), (QStringList { A, B }));
		QCOMPARE (Shown (), QStringList { A });

		QTRY_COMPARE (Alive (), QStringList { B });
		QCOMPARE (Shown (), QStringList { B });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testReplacingTheDisplayedOneShowsTheReplacement ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("a"_qs, A2));

		QTRY_COMPARE (Alive (), QStringList { A2 });
		QCOMPARE (Shown (), QStringList { A2 });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testReplacingTheDisplayedOneTwiceKeepsOnlyTheLatest ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("a"_qs, A2));
		plugin.Handle (MakeTestNotification ("a"_qs, A3));

		QTRY_VERIFY (!Alive ().contains (A));
		QCOMPARE (Alive (), QStringList { A3 });
		QCOMPARE (Shown (), QStringList { A3 });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testReplacingAQueuedOneKeepsTheDisplayedOne ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("b"_qs, B));
		plugin.Handle (MakeTestNotification ("b"_qs, B2));

		QTRY_COMPARE (Alive (), (QStringList { A, B2 }));
		QCOMPARE (Shown (), QStringList { A });

		QTRY_COMPARE (Alive (), QStringList { B2 });
		QCOMPARE (Shown (), QStringList { B2 });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testRepeatingTheDisplayedOneUnchangedRestartsItsTimeout_data ()
	{
		AddRepeatedNotifications ();
	}

	void QueueTest::testRepeatingTheDisplayedOneUnchangedRestartsItsTimeout ()
	{
		const auto timeout = 1000;
		QFETCH (Entity, notification);
		notification.Additional_ [EF::NotificationTimeout] = timeout;

		Plugin plugin;
		plugin.Handle (notification);
		const auto displayed = Notifications ();
		QSignalSpy closeRequested { displayed.value (0), &KinotifyWidget::initiateCloseNotification };
		QTest::qWait (timeout / 2);

		plugin.Handle (notification);
		QElapsedTimer sinceRepeat;
		sinceRepeat.start ();
		QCOMPARE (Notifications (), displayed);

		QVERIFY (closeRequested.wait ());
		// coarse timers fire up to 5% early
		QVERIFY (sinceRepeat.elapsed () >= timeout * 9 / 10);

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testRepeatingAClosingOneUnchangedShowsItAnew_data ()
	{
		AddRepeatedNotifications ();
	}

	void QueueTest::testRepeatingAClosingOneUnchangedShowsItAnew ()
	{
		QFETCH (const Entity, notification);

		Plugin plugin;
		plugin.Handle (notification);
		const QPointer closing { Notifications ().value (0) };
		QSignalSpy closeRequested { closing, &KinotifyWidget::initiateCloseNotification };
		QVERIFY (closeRequested.wait ());

		plugin.Handle (notification);
		plugin.Handle (notification);
		QCOMPARE (Notifications ().size (), 2);

		QTRY_VERIFY (!closing);
		QCOMPARE (Shown (), QStringList { A });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testClosingTheDisplayedOneShowsTheNextOne ()
	{
		Plugin plugin;
		plugin.Handle (MakeLastingNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("b"_qs, B));
		QCoreApplication::processEvents ();

		plugin.Handle (MakeTestClose ("a"_qs));
		QTRY_COMPARE (Alive (), QStringList { B });
		QCOMPARE (Shown (), QStringList { B });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testClosingAJustShownOneDropsIt ()
	{
		Plugin plugin;
		plugin.Handle (MakeLastingNotification ("a"_qs, A));
		plugin.Handle (MakeTestClose ("a"_qs));

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testClosingAQueuedOneKeepsTheDisplayedOne ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("b"_qs, B));
		plugin.Handle (MakeTestClose ("b"_qs));

		QTRY_COMPARE (Alive (), QStringList { A });
		QCOMPARE (Shown (), QStringList { A });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testRepeatingAClosedOneShowsItAnew ()
	{
		Plugin plugin;
		plugin.Handle (MakeLastingNotification ("a"_qs, A));
		const QPointer closed { Notifications ().value (0) };
		plugin.Handle (MakeTestClose ("a"_qs));
		plugin.Handle (MakeTestNotification ("a"_qs, A));

		QTRY_VERIFY (!closed);
		QCOMPARE (Shown (), QStringList { A });

		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testClosingWithoutAnIdKeepsTheOnesWithoutAnId ()
	{
		auto withoutId = MakeLastingNotification ("a"_qs, A);
		withoutId.Additional_.remove (EF::NotificationId);

		Plugin plugin;
		plugin.Handle (withoutId);
		QCoreApplication::processEvents ();
		QSignalSpy closeRequested { Notifications ().value (0), &KinotifyWidget::initiateCloseNotification };

		plugin.Handle (Util::MakeNotificationClose ({}));
		QCoreApplication::processEvents ();
		QVERIFY (closeRequested.isEmpty ());
		QCOMPARE (Shown (), QStringList { A });
	}

	void QueueTest::testClickedOneClosesAsDismissed ()
	{
		CloseWatcher watcher;
		Plugin plugin;
		plugin.Handle (watcher.Watch (MakeLastingNotification ("a"_qs, A)));
		QCoreApplication::processEvents ();

		QTest::mouseClick (Notifications ().value (0), Qt::LeftButton);
		QTRY_COMPARE (watcher.Closes_, Closes_t { Dismissed });
	}

	void QueueTest::testActionOfAFadingOneIsTriggeredBeforeItCloses ()
	{
		CloseWatcher watcher;
		std::optional<Closes_t> closesSeenByTheAction;
		auto notification = MakeTestNotification ("a"_qs, A);
		const auto actions = new Util::NotificationActionHandler { notification };
		actions->AddFunction ("An action"_qs, [&] { closesSeenByTheAction = watcher.Closes_; });

		Plugin plugin;
		plugin.Handle (watcher.Watch (notification));
		const auto fading = Notifications ().value (0);
		QSignalSpy closeRequested { fading, &KinotifyWidget::initiateCloseNotification };
		QVERIFY (closeRequested.wait ());

		QTest::mouseClick (fading->findChild<QPushButton*> (), Qt::LeftButton);
		QTRY_COMPARE (watcher.Closes_, Closes_t { Dismissed });
		QCOMPARE (closesSeenByTheAction, std::optional { Closes_t {} });
	}

	void QueueTest::testActionClosesItUnlessItKeepsIt ()
	{
		CloseWatcher watcher;
		QStringList invoked;
		auto notification = MakeLastingNotification ("a"_qs, A);
		const auto actions = new Util::NotificationActionHandler { notification };
		actions->AddFunction ("Keeping"_qs,
				[&] { invoked << "Keeping"_qs; },
				Util::NotificationActionHandler::Afterwards::Keep);
		actions->AddFunction ("Closing"_qs, [&] { invoked << "Closing"_qs; });

		Plugin plugin;
		plugin.Handle (watcher.Watch (notification));
		QCoreApplication::processEvents ();
		const auto popup = Notifications ().value (0);
		const auto& buttons = popup->findChildren<QPushButton*> ();
		QSignalSpy closeRequested { popup, &KinotifyWidget::initiateCloseNotification };

		QTest::mouseClick (buttons.value (0), Qt::LeftButton);
		QTRY_COMPARE (invoked, QStringList { "Keeping"_qs });
		QVERIFY (closeRequested.isEmpty ());

		QTest::mouseClick (buttons.value (1), Qt::LeftButton);
		QTRY_COMPARE (watcher.Closes_, Closes_t { Dismissed });
		QCOMPARE (invoked, (QStringList { "Keeping"_qs, "Closing"_qs }));
	}

	void QueueTest::testOneClosedOnRequestClosesAsCancelled_data ()
	{
		QTest::addColumn<bool> ("isQueued");

		QTest::newRow ("displayed") << false;
		QTest::newRow ("queued") << true;
	}

	void QueueTest::testOneClosedOnRequestClosesAsCancelled ()
	{
		QFETCH (const bool, isQueued);

		CloseWatcher watcher;
		Plugin plugin;
		if (isQueued)
			plugin.Handle (MakeLastingNotification ("b"_qs, B));
		plugin.Handle (watcher.Watch (MakeLastingNotification ("a"_qs, A)));
		QCoreApplication::processEvents ();

		plugin.Handle (MakeTestClose ("a"_qs));
		QTRY_COMPARE (watcher.Closes_, Closes_t { Cancelled });
	}

	void QueueTest::testReplacedOneClosesAsReplaced_data ()
	{
		QTest::addColumn<QString> ("newBody");

		QTest::newRow ("by one with another text") << A2;
		QTest::newRow ("by an unchanged one") << A;
	}

	void QueueTest::testReplacedOneClosesAsReplaced ()
	{
		QFETCH (const QString, newBody);

		CloseWatcher old;
		CloseWatcher replacement;
		Plugin plugin;
		plugin.Handle (old.Watch (MakeLastingNotification ("a"_qs, A)));
		plugin.Handle (replacement.Watch (MakeLastingNotification ("a"_qs, newBody)));

		QTRY_COMPARE (old.Closes_, Closes_t { Replaced });
		QVERIFY (replacement.Closes_.isEmpty ());
	}

	void QueueTest::testOnesMergedIntoOnePopupCloseWithIt ()
	{
		auto withoutId = MakeTestNotification ("a"_qs, A);
		withoutId.Additional_.remove (EF::NotificationId);

		CloseWatcher first;
		CloseWatcher second;
		Plugin plugin;
		plugin.Handle (first.Watch (withoutId));
		plugin.Handle (second.Watch (withoutId));
		QCOMPARE (Notifications ().size (), 1);

		QTRY_COMPARE (first.Closes_, Closes_t { Expired });
		QTRY_COMPARE (second.Closes_, Closes_t { Expired });
	}

	void QueueTest::testReplacingOneKeepsAnotherInTheSamePopupOpen_data ()
	{
		QTest::addColumn<QString> ("newBody");
		QTest::addColumn<QStringList> ("alive");

		QTest::newRow ("by an unchanged one") << A << QStringList { A };
		QTest::newRow ("by one with another text") << A2 << QStringList { A, A2 };
	}

	void QueueTest::testReplacingOneKeepsAnotherInTheSamePopupOpen ()
	{
		QFETCH (const QString, newBody);
		QFETCH (const QStringList, alive);

		CloseWatcher old;
		CloseWatcher other;
		Plugin plugin;
		plugin.Handle (old.Watch (MakeLastingNotification ("a"_qs, A)));
		plugin.Handle (other.Watch (MakeLastingNotification ("b"_qs, A)));
		plugin.Handle (MakeLastingNotification ("a"_qs, newBody));

		QTRY_COMPARE (old.Closes_, Closes_t { Replaced });
		QVERIFY (other.Closes_.isEmpty ());
		QCOMPARE (Alive (), alive);
	}

	void QueueTest::testClosingOneKeepsAnotherInTheSamePopupOpen_data ()
	{
		QTest::addColumn<bool> ("isMergedOneClosedFirst");

		QTest::newRow ("the one the popup was made for") << false;
		QTest::newRow ("the one merged into the popup") << true;
	}

	void QueueTest::testClosingOneKeepsAnotherInTheSamePopupOpen ()
	{
		QFETCH (const bool, isMergedOneClosedFirst);

		CloseWatcher closedFirst;
		CloseWatcher closedLast;
		Plugin plugin;
		if (isMergedOneClosedFirst)
			plugin.Handle (closedLast.Watch (MakeLastingNotification ("last"_qs, A)));
		plugin.Handle (closedFirst.Watch (MakeLastingNotification ("first"_qs, A)));
		if (!isMergedOneClosedFirst)
			plugin.Handle (closedLast.Watch (MakeLastingNotification ("last"_qs, A)));
		QCoreApplication::processEvents ();
		const auto& popups = Notifications ();
		QCOMPARE (popups.size (), 1);
		QSignalSpy closeRequested { popups.value (0), &KinotifyWidget::initiateCloseNotification };

		plugin.Handle (MakeTestClose ("first"_qs));
		QTRY_COMPARE (closedFirst.Closes_, Closes_t { Cancelled });
		QVERIFY (closedLast.Closes_.isEmpty ());
		QVERIFY (closeRequested.isEmpty ());

		plugin.Handle (MakeTestClose ("last"_qs));
		QTRY_COMPARE (closedLast.Closes_, Closes_t { Cancelled });
		QTRY_VERIFY (Alive ().isEmpty ());
	}

	void QueueTest::testClickedOneClosedOnRequestClosesAsDismissed_data ()
	{
		QTest::addColumn<bool> ("isMerged");

		QTest::newRow ("alone in its popup") << false;
		QTest::newRow ("with another one in its popup") << true;
	}

	void QueueTest::testClickedOneClosedOnRequestClosesAsDismissed ()
	{
		QFETCH (const bool, isMerged);

		CloseWatcher watcher;
		Plugin plugin;
		plugin.Handle (watcher.Watch (MakeLastingNotification ("a"_qs, A)));
		if (isMerged)
			plugin.Handle (MakeLastingNotification ("b"_qs, A));
		QCoreApplication::processEvents ();

		QTest::mouseClick (Notifications ().value (0), Qt::LeftButton);
		plugin.Handle (MakeTestClose ("a"_qs));
		QTRY_COMPARE (watcher.Closes_, Closes_t { Dismissed });
	}

	void QueueTest::testOneNotShownClosesTheOneItReplaces_data ()
	{
		QTest::addColumn<QString> ("newBody");

		QTest::newRow ("with another text") << A2;
		QTest::newRow ("unchanged") << A;
	}

	void QueueTest::testOneNotShownClosesTheOneItReplaces ()
	{
		QFETCH (const QString, newBody);

		CloseWatcher old;
		CloseWatcher replacement;
		Plugin plugin;
		plugin.Handle (old.Watch (MakeLastingNotification ("a"_qs, A)));
		QCoreApplication::processEvents ();

		IsFullScreen = true;
		plugin.Handle (replacement.Watch (MakeLastingNotification ("a"_qs, newBody)));

		QTRY_VERIFY (Alive ().isEmpty ());
		QCOMPARE (old.Closes_, Closes_t { Replaced });
		QCOMPARE (replacement.Closes_, Closes_t { NotShown });
	}

	void QueueTest::testOneNotShownKeepsAnotherInThePopupOfTheOneItReplaces ()
	{
		CloseWatcher old;
		CloseWatcher other;
		Plugin plugin;
		plugin.Handle (old.Watch (MakeLastingNotification ("a"_qs, A)));
		plugin.Handle (other.Watch (MakeLastingNotification ("b"_qs, A)));
		QCoreApplication::processEvents ();
		QSignalSpy closeRequested { Notifications ().value (0), &KinotifyWidget::initiateCloseNotification };

		IsFullScreen = true;
		plugin.Handle (MakeLastingNotification ("a"_qs, A2));

		QTRY_COMPARE (old.Closes_, Closes_t { Replaced });
		QVERIFY (other.Closes_.isEmpty ());
		QVERIFY (closeRequested.isEmpty ());
	}

	void QueueTest::testOneNotShownIsNotHeld ()
	{
		CloseWatcher watcher;
		const auto& notification = watcher.Watch (MakeLastingNotification ("a"_qs, A));

		IsFullScreen = true;
		Plugin plugin;
		plugin.Handle (notification);
		const Util::NotificationHold shownElsewhere { notification };
		QCoreApplication::processEvents ();

		QVERIFY (Alive ().isEmpty ());
		QVERIFY (watcher.Closes_.isEmpty ());
	}

	void QueueTest::testReleaseDropsAllNotifications ()
	{
		Plugin plugin;
		plugin.Handle (MakeTestNotification ("a"_qs, A));
		plugin.Handle (MakeTestNotification ("b"_qs, B));
		plugin.Release ();
		QVERIFY (Alive ().isEmpty ());
	}
}
