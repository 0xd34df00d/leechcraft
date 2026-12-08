/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "serverobjecttest.h"
#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <QCoreApplication>
#include <QHash>
#include <QTest>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/structures.h>
#include <util/sll/qtutil.h>
#include <util/sll/unreachable.h>
#include <util/test/randomwalk.h>
#include <util/xpc/an/constants.h>
#include <util/xpc/an/entityfields.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/notificationclose.h>
#include "../serverobject.h"

QTEST_GUILESS_MAIN (LC::Laughty::ServerObjectTest)

namespace LC::Laughty
{
	namespace
	{
		using enum Util::NotificationCloseReason;

		struct CoreProxy : ICoreProxy
		{
			IEntityManager& EntityManager_;

			explicit CoreProxy (IEntityManager& entityManager)
			: EntityManager_ { entityManager }
			{
			}

			QNetworkAccessManager* GetNetworkAccessManager () const override
			{
				return nullptr;
			}

			IShortcutProxy* GetShortcutProxy () const override
			{
				return nullptr;
			}

			Util::BaseSettingsManager* GetSettingsManager () const override
			{
				return nullptr;
			}

			IIconThemeManager* GetIconThemeManager () const override
			{
				return nullptr;
			}

			IColorThemeManager* GetColorThemeManager () const override
			{
				return nullptr;
			}

			IRootWindowsManager* GetRootWindowsManager () const override
			{
				return nullptr;
			}

			ITagsManager* GetTagsManager () const override
			{
				return nullptr;
			}

			QStringList GetSearchCategories () const override
			{
				return {};
			}

			IPluginsManager* GetPluginsManager () const override
			{
				return nullptr;
			}

			IEntityManager* GetEntityManager () const override
			{
				return &EntityManager_;
			}

			QString GetVersion () const override
			{
				return {};
			}

			void RegisterSkinnable (QAction*) override
			{
			}

			bool IsShuttingDown () override
			{
				return false;
			}
		};

		uint ToServerReason (Util::NotificationCloseReason reason)
		{
			switch (reason)
			{
			case Expired:
				return 1;
			case Dismissed:
				return 2;
			case Cancelled:
				return 3;
			case NotShown:
			case Replaced:
				return 4;
			}

			Util::Unreachable ();
		}

		QString DescribeSent (uint id, bool isEvent, const QList<Util::NotificationActionHandler::Action>& actions)
		{
			auto description = (isEvent ? "event %1 sent"_qs : "notification %1 sent"_qs).arg (id);
			for (const auto& action : actions)
			{
				const auto isKeeping = action.Afterwards_ == Util::NotificationActionHandler::Afterwards::Keep;
				description += (isKeeping ? ", %1 keeps it"_qs : ", %1 closes it"_qs).arg (action.Name_);
			}
			return description;
		}

		QString DescribeNotify (uint id)
		{
			return "Notify returned %1"_qs.arg (id);
		}

		QString DescribeAction (uint id, const QString& key)
		{
			return "ActionInvoked (%1, %2)"_qs.arg (id).arg (key);
		}

		QString DescribeClose (uint id, uint reason)
		{
			return "NotificationClosed (%1, %2)"_qs.arg (id).arg (reason);
		}

		QString DescribeCancel (uint id)
		{
			return "cancel of %1"_qs.arg (id);
		}

		QString DescribeCloseRequest (uint id, bool wasOpen)
		{
			return "CloseNotification (%1) returned %2"_qs.arg (id).arg (wasOpen);
		}

		struct WalkCounts
		{
			int StaleReports_ = 0;
			int ClosedForOwnReason_ = 0;
			int ReplacedBeforeItsReport_ = 0;
			int ActionsOfClosed_ = 0;
			int ClosesOfClosed_ = 0;
			int ReplacedUnopened_ = 0;
			int IdsPastNamedOnes_ = 0;
			int SkippedIds_ = 0;
			int PersistenceChanges_ = 0;
		} Counts;

		struct ServerWalk : IEntityManager
		{
			ServerObject Server_ { std::make_shared<CoreProxy> (*this) };

			QStringList Events_;
			QStringList Expected_;

			std::optional<Entity> Sent_;

			struct Shown
			{
				uint Id_;
				int Generation_;
				bool IsResident_;
				bool HonoursCancels_;
				QObject_ptr ActionHandler_;
				Util::NotificationHold Hold_;
			};
			QList<Shown> Shown_;

			struct Report
			{
				uint Id_;
				int Generation_;
				Util::NotificationCloseReason Reason_;
			};
			QList<Report> Reports_;

			struct Open
			{
				int Generation_;
				bool IsPersistent_;
				Util::NotificationCloseReason OwnReason_ = NotShown;
			};
			QHash<uint, Open> Open_;
			QList<uint> Used_;
			uint LastId_ = 0;
			bool IsLastIdNamed_ = false;
			int LastGeneration_ = 0;

			ServerWalk ()
			{
				QObject::connect (&Server_,
						&ServerObject::ActionInvoked,
						&Server_,
						[this] (uint id, const QString& key) { Events_ << DescribeAction (id, key); });
				QObject::connect (&Server_,
						&ServerObject::NotificationClosed,
						&Server_,
						[this] (uint id, uint reason) { Events_ << DescribeClose (id, reason); });
			}

			DelegationResult DelegateEntity (Entity, QObject*) override
			{
				return {};
			}

			bool HandleEntity (Entity e, QObject*) override
			{
				const auto isEvent = e.Additional_.contains (AN::EF::EventID);
				const auto& idString = isEvent ?
						e.Additional_ [AN::EF::EventID].toString () :
						e.Additional_ [EF::NotificationId].toString ().section ('/', 1);
				const auto id = idString.toUInt ();

				if (e.Additional_.value (AN::EF::EventCategory).toString () != AN::CatEventCancel)
				{
					Events_ << DescribeSent (id, isEvent, Util::NotificationActionHandler::GetActions (e));
					Sent_ = std::move (e);
					return true;
				}

				Events_ << DescribeCancel (id);
				for (auto pos = Shown_.begin (); pos != Shown_.end (); )
					if (pos->Id_ == id && pos->HonoursCancels_)
					{
						pos->Hold_.Release (Cancelled);
						Reports_ << Report { id, pos->Generation_, Cancelled };
						pos = Shown_.erase (pos);
					}
					else
						++pos;
				return true;
			}

			bool CouldHandle (const Entity&) override
			{
				return true;
			}

			QList<QObject*> GetPossibleHandlers (const Entity&) override
			{
				return {};
			}

			uint DrawId (Util::Choices& choices) const
			{
				enum Choice { NoId, NextId, MaxId, UsedIds };

				const auto choice = choices.Draw (UsedIds + static_cast<int> (Used_.size ()));
				switch (choice)
				{
				case NoId:
					return 0;
				case NextId:
					return LastId_ + 1;
				case MaxId:
					return std::numeric_limits<uint>::max ();
				default:
					return Used_ [choice - UsedIds];
				}
			}

			uint TakeExpectedId (uint replacesId)
			{
				if (replacesId)
				{
					if (!Open_.contains (replacesId))
						++Counts.ReplacedUnopened_;
					if (replacesId > LastId_)
					{
						LastId_ = replacesId;
						IsLastIdNamed_ = true;
					}
					return replacesId;
				}

				if (std::exchange (IsLastIdNamed_, false))
					++Counts.IdsPastNamedOnes_;
				for (uint step = 1; ; ++step)
					if (const auto id = LastId_ + step;
						id && !Open_.contains (id))
					{
						if (step > 1)
							++Counts.SkippedIds_;
						LastId_ = id;
						return id;
					}
			}

			void Notify (Util::Choices& choices)
			{
				enum Presentation { Shows, ShowsIgnoringCancels, DoesNotShow, PresentationsCount };
				enum Actions { NoAction, Action, ResidentAction, ActionsCount };

				const auto replacesId = DrawId (choices);
				const auto presentation = choices.Draw (PresentationsCount);
				const auto actions = choices.Draw (ActionsCount);
				const auto expireTimeout = choices.Draw (2) * 1000;
				const auto isTransient = choices.Draw (2) == 1;

				const auto generation = ++LastGeneration_;
				const auto isPersistent = !expireTimeout && !isTransient;
				const auto expectedId = TakeExpectedId (replacesId);
				if (!Used_.contains (expectedId))
					Used_ << expectedId;
				if (const auto pos = Open_.constFind (expectedId);
					pos != Open_.cend () && pos->IsPersistent_ != isPersistent)
				{
					++Counts.PersistenceChanges_;
					ExpectWithdrawal (expectedId, Replaced);
				}

				QList<Util::NotificationActionHandler::Action> expectedActions;
				if (actions == Action)
					expectedActions.push_back ({ "Act"_qs, Util::NotificationActionHandler::Afterwards::Close });
				if (actions == ResidentAction)
					expectedActions.push_back ({ "Act"_qs, Util::NotificationActionHandler::Afterwards::Keep });
				Expected_ << DescribeSent (expectedId, isPersistent, expectedActions) << DescribeNotify (expectedId);

				QVariantMap hints;
				if (actions == ResidentAction)
					hints ["resident"_qs] = true;
				if (isTransient)
					hints ["transient"_qs] = true;
				const auto id = Server_.Notify ("app"_qs,
						replacesId,
						{},
						"summary"_qs,
						"body"_qs,
						actions == NoAction ? QStringList {} : QStringList { QString::number (generation), "Act"_qs },
						hints,
						expireTimeout);
				Events_ << DescribeNotify (id);

				const auto isLatest = [&] (const Report& report)
				{
					return report.Id_ == expectedId && report.Generation_ == Open_.value (expectedId).Generation_;
				};
				if (Open_.contains (expectedId) && std::ranges::any_of (Reports_, isLatest))
					++Counts.ReplacedBeforeItsReport_;
				Open_ [expectedId] = { .Generation_ = generation, .IsPersistent_ = isPersistent };

				if (!Sent_)
					return;

				const auto notification = *std::exchange (Sent_, {});
				if (presentation == DoesNotShow)
				{
					Reports_ << Report { expectedId, generation, NotShown };
					return;
				}

				Shown_ << Shown
						{
							.Id_ = expectedId,
							.Generation_ = generation,
							.IsResident_ = actions == ResidentAction,
							.HonoursCancels_ = presentation == Shows,
							.ActionHandler_ = notification.Additional_ [EF::HandlingObject].value<QObject_ptr> (),
							.Hold_ = Util::NotificationHold { notification },
						};
			}

			void StopShowing (Util::Choices& choices)
			{
				if (Shown_.isEmpty ())
					return;

				auto shown = Shown_.takeAt (choices.Draw (Shown_.size ()));
				const auto reasonsCount = static_cast<int> (Replaced) + 1;
				const auto reason = static_cast<Util::NotificationCloseReason> (choices.Draw (reasonsCount));
				shown.Hold_.Release (reason);
				Reports_ << Report { shown.Id_, shown.Generation_, reason };
			}

			void InvokeAction (Util::Choices& choices)
			{
				QList<int> withActions;
				for (int i = 0; i < Shown_.size (); ++i)
					if (Shown_ [i].ActionHandler_)
						withActions << i;
				if (withActions.isEmpty ())
					return;

				const auto shown = Shown_ [withActions [choices.Draw (withActions.size ())]];
				if (Open_.contains (shown.Id_))
				{
					Expected_ << DescribeAction (shown.Id_, QString::number (shown.Generation_));
					if (!shown.IsResident_)
						ExpectWithdrawal (shown.Id_, Dismissed);
				}
				else
					++Counts.ActionsOfClosed_;

				QMetaObject::invokeMethod (shown.ActionHandler_.get (),
						"notificationActionTriggered",
						Q_ARG (int, 0));
			}

			void Close (Util::Choices& choices)
			{
				const auto id = DrawId (choices);
				const auto isOpen = Open_.contains (id);
				if (isOpen)
					ExpectWithdrawal (id, Cancelled);
				else
					++Counts.ClosesOfClosed_;
				Expected_ << DescribeCloseRequest (id, isOpen);

				Events_ << DescribeCloseRequest (id, Server_.CloseNotification (id));
			}

			void ProcessEvents (Util::Choices&)
			{
				DeliverReports ();
			}

			void ExpectWithdrawal (uint id, Util::NotificationCloseReason reason)
			{
				auto& open = Open_ [id];
				open.OwnReason_ = std::max (open.OwnReason_, reason);
				Expected_ << DescribeCancel (id);
			}

			void DeliverReports ()
			{
				QCoreApplication::processEvents ();

				for (const auto& report : std::exchange (Reports_, {}))
				{
					const auto pos = Open_.find (report.Id_);
					if (pos == Open_.end () || pos->Generation_ != report.Generation_)
					{
						++Counts.StaleReports_;
						continue;
					}

					if (pos->OwnReason_ > report.Reason_)
						++Counts.ClosedForOwnReason_;
					const auto reason = std::max (pos->OwnReason_, report.Reason_);
					Expected_ << DescribeClose (report.Id_, ToServerReason (reason));
					Open_.erase (pos);
				}
			}

			std::optional<QString> Check ()
			{
				const auto& events = std::exchange (Events_, {});
				const auto& expected = std::exchange (Expected_, {});
				if (events == expected)
					return {};

				return "the server did [%1], expected [%2]"_qs.arg (events.join ("; "_qs), expected.join ("; "_qs));
			}

			std::optional<QString> Finish ()
			{
				DeliverReports ();
				return Check ();
			}
		};
	}

	void ServerObjectTest::testRandomWalks ()
	{
		Util::RunRandomWalks<ServerWalk> ({ .Seed_ = 20261207, .Walks_ = 10000, .Steps_ = 48 },
				{
					{ "notify"_qs, &ServerWalk::Notify },
					{ "stop showing a notification"_qs, &ServerWalk::StopShowing },
					{ "invoke an action"_qs, &ServerWalk::InvokeAction },
					{ "close a notification"_qs, &ServerWalk::Close },
					{ "process events"_qs, &ServerWalk::ProcessEvents },
				});
		if (QTest::currentTestFailed ())
			return;

		QCOMPARE_GT (Counts.StaleReports_, 0);
		QCOMPARE_GT (Counts.ClosedForOwnReason_, 0);
		QCOMPARE_GT (Counts.ReplacedBeforeItsReport_, 0);
		QCOMPARE_GT (Counts.ActionsOfClosed_, 0);
		QCOMPARE_GT (Counts.ClosesOfClosed_, 0);
		QCOMPARE_GT (Counts.ReplacedUnopened_, 0);
		QCOMPARE_GT (Counts.IdsPastNamedOnes_, 0);
		QCOMPARE_GT (Counts.SkippedIds_, 0);
		QCOMPARE_GT (Counts.PersistenceChanges_, 0);
	}
}
