/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "notificationclosetest.h"
#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <QCoreApplication>
#include <QTest>
#include <interfaces/structures.h>
#include <util/sll/qtutil.h>
#include <util/test/randomwalk.h>
#include "notificationclose.h"

QTEST_GUILESS_MAIN (LC::Util::NotificationCloseTest)

namespace LC::Util
{
	namespace
	{
		using enum NotificationCloseReason;

		using Closes_t = QList<NotificationCloseReason>;

		struct Watched
		{
			QObject Context_;
			Closes_t Closes_;
			Entity Notification_;

			Watched ()
			{
				WatchNotificationClose (Notification_, &Context_,
						[this] (NotificationCloseReason reason) { Closes_ << reason; });
			}

			Closes_t GetCloses ()
			{
				QCoreApplication::processEvents ();
				return Closes_;
			}
		};
	}

	void NotificationCloseTest::testClosesForTheStrongestReason_data ()
	{
		QTest::addColumn<NotificationCloseReason> ("firstReason");
		QTest::addColumn<NotificationCloseReason> ("secondReason");
		QTest::addColumn<NotificationCloseReason> ("closeReason");

		QTest::newRow ("dismissed, then cancelled") << Dismissed << Cancelled << Dismissed;
		QTest::newRow ("cancelled, then dismissed") << Cancelled << Dismissed << Dismissed;
		QTest::newRow ("expired, then cancelled") << Expired << Cancelled << Cancelled;
		QTest::newRow ("expired, then not shown") << Expired << NotShown << Expired;
		QTest::newRow ("dismissed, then replaced") << Dismissed << Replaced << Replaced;
		QTest::newRow ("replaced, then dismissed") << Replaced << Dismissed << Replaced;
	}

	void NotificationCloseTest::testClosesForTheStrongestReason ()
	{
		QFETCH (const NotificationCloseReason, firstReason);
		QFETCH (const NotificationCloseReason, secondReason);
		QFETCH (const NotificationCloseReason, closeReason);

		Watched watched;
		NotificationHold first { watched.Notification_ };
		NotificationHold second { watched.Notification_ };

		first.Release (firstReason);
		second.Release (secondReason);
		QCOMPARE (watched.GetCloses (), Closes_t { closeReason });
	}

	void NotificationCloseTest::testHandlerIsCalledFromTheEventLoop ()
	{
		Watched watched;
		NotificationHold { watched.Notification_ }.Release (Expired);
		QVERIFY (watched.Closes_.isEmpty ());

		QCOMPARE (watched.GetCloses (), Closes_t { Expired });
	}

	void NotificationCloseTest::testHandlerIsNotCalledOnceTheContextIsGone_data ()
	{
		QTest::addColumn<bool> ("isGoneBeforeTheClose");

		QTest::newRow ("gone before the close") << true;
		QTest::newRow ("gone between the close and the call") << false;
	}

	void NotificationCloseTest::testHandlerIsNotCalledOnceTheContextIsGone ()
	{
		QFETCH (const bool, isGoneBeforeTheClose);

		auto context = std::make_unique<QObject> ();
		bool isCalled = false;
		Entity notification;
		WatchNotificationClose (notification, context.get (),
				[&isCalled] (NotificationCloseReason) { isCalled = true; });
		NotificationHold popup { notification };

		if (isGoneBeforeTheClose)
			context.reset ();
		popup.Release (Expired);
		context.reset ();

		QCoreApplication::processEvents ();
		QVERIFY (!isCalled);
	}

	namespace
	{
		struct WalkCounts
		{
			int ClosedByHolds_ = 0;
			int ClosedUnheld_ = 0;
			int HeldAfterTheClose_ = 0;
		} Counts;

		struct CloseWalk
		{
			Watched Watched_;
			QList<Entity> Copies_ { std::exchange (Watched_.Notification_, {}) };

			struct Handle
			{
				NotificationHold Hold_;
				int Index_;
			};
			QList<Handle> Handles_;

			struct Held
			{
				int Handles_ = 1;
				bool IsReleased_ = false;
			};
			QList<Held> Held_;

			NotificationCloseReason Strongest_ = NotShown;
			std::optional<NotificationCloseReason> Expected_;

			void CopyNotification (Choices& choices)
			{
				if (!Copies_.isEmpty ())
					Copies_ << Entity { Copies_ [choices.Draw (Copies_.size ())] };
			}

			void DropNotification (Choices& choices)
			{
				if (!Copies_.isEmpty ())
					Copies_.removeAt (choices.Draw (Copies_.size ()));
			}

			void Hold (Choices& choices)
			{
				if (Copies_.isEmpty ())
					return;

				const auto index = static_cast<int> (Held_.size ());
				Handles_ << Handle { NotificationHold { Copies_ [choices.Draw (Copies_.size ())] }, index };
				Held_ << Held { .IsReleased_ = Expected_.has_value () };
				if (Expected_)
					++Counts.HeldAfterTheClose_;
			}

			void CopyHold (Choices& choices)
			{
				if (Handles_.isEmpty ())
					return;

				const auto handle = Handles_ [choices.Draw (Handles_.size ())];
				++Held_ [handle.Index_].Handles_;
				Handles_ << handle;
			}

			void DropHold (Choices& choices)
			{
				if (Handles_.isEmpty ())
					return;

				const auto handle = Handles_.takeAt (choices.Draw (Handles_.size ()));
				if (!--Held_ [handle.Index_].Handles_)
					MarkReleased (handle.Index_, NotShown);
			}

			void Release (Choices& choices)
			{
				if (Handles_.isEmpty ())
					return;

				auto& handle = Handles_ [choices.Draw (Handles_.size ())];
				const auto reasonsCount = static_cast<int> (Replaced) + 1;
				const auto reason = static_cast<NotificationCloseReason> (choices.Draw (reasonsCount));
				handle.Hold_.Release (reason);
				MarkReleased (handle.Index_, reason);
			}

			void MarkReleased (int index, NotificationCloseReason reason)
			{
				if (!std::exchange (Held_ [index].IsReleased_, true))
					Strongest_ = std::max (Strongest_, reason);
			}

			std::optional<QString> Check ()
			{
				if (!Expected_)
				{
					const auto isReleased = [] (const Held& held) { return held.IsReleased_; };
					if (!Held_.isEmpty () && std::ranges::all_of (Held_, isReleased))
					{
						Expected_ = Strongest_;
						++Counts.ClosedByHolds_;
					}
					else if (Held_.isEmpty () && Copies_.isEmpty ())
					{
						Expected_ = NotShown;
						++Counts.ClosedUnheld_;
					}
				}

				const auto& expected = Expected_ ? Closes_t { *Expected_ } : Closes_t {};
				const auto& closes = Watched_.GetCloses ();
				if (closes == expected)
					return {};

				const auto describe = [] (const Closes_t& reasons)
				{
					QStringList result;
					for (const auto reason : reasons)
						result << QString::number (static_cast<int> (reason));
					return '[' + result.join (", "_qs) + ']';
				};
				return "closed for the reasons %1, expected %2"_qs.arg (describe (closes), describe (expected));
			}
		};
	}

	void NotificationCloseTest::testRandomWalks ()
	{
		RunRandomWalks<CloseWalk> ({ .Seed_ = 20261206, .Walks_ = 10000, .Steps_ = 32 },
				{
					{ "copy the notification", &CloseWalk::CopyNotification },
					{ "drop a copy of the notification", &CloseWalk::DropNotification },
					{ "hold", &CloseWalk::Hold },
					{ "copy a hold", &CloseWalk::CopyHold },
					{ "drop a copy of a hold", &CloseWalk::DropHold },
					{ "release a hold", &CloseWalk::Release },
				});

		QVERIFY (Counts.ClosedByHolds_ > 0);
		QVERIFY (Counts.ClosedUnheld_ > 0);
		QVERIFY (Counts.HeldAfterTheClose_ > 0);
	}
}
