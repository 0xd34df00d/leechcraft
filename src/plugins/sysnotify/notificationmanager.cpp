/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "notificationmanager.h"
#include <algorithm>
#include <chrono>
#include <utility>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QIcon>
#include <QDBusMetaType>
#include <QtDebug>
#include <interfaces/structures.h>
#include <interfaces/core/icoreproxy.h>
#include <util/sll/qtutil.h>
#include <util/sll/unreachable.h>
#include <util/threads/coro.h>
#include <util/threads/coro/dbus.h>
#include <util/threads/coro/waitfor.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/util.h>
#include "bodymarkup.h"
#include "imagehint.h"

namespace LC
{
namespace Sysnotify
{
	namespace
	{
		Util::NotificationCloseReason ToCloseReason (uint serverReason)
		{
			switch (serverReason)
			{
			case 1:
				return Util::NotificationCloseReason::Expired;
			case 2:
				return Util::NotificationCloseReason::Dismissed;
			case 3:
				return Util::NotificationCloseReason::Cancelled;
			default:
				return Util::NotificationCloseReason::NotShown;
			}
		}
	}

	NotificationManager::NotificationManager (QObject *parent)
	: QObject { parent }
	, Server_
	{
		{
			.Service = "org.freedesktop.Notifications"_qs,
			.Path = "/org/freedesktop/Notifications"_qs,
			.Interface = "org.freedesktop.Notifications"_qs,
		}
	}
	{
		qDBusRegisterMetaType<ImageHint> ();

		const auto watcher = new QDBusServiceWatcher
		{
			Server_.Service,
			Server_.Conn,
			QDBusServiceWatcher::WatchForOwnerChange,
			this
		};
		connect (watcher,
				&QDBusServiceWatcher::serviceOwnerChanged,
				this,
				[this] (const QString&, const QString&, const QString& newOwner)
				{
					HandleServerChanged (newOwner);
				});
		HandleServerChanged (Server_.Conn.interface ()->serviceOwner (Server_.Service).value ());

		Server_.Connect ("ActionInvoked"_qs, this, &NotificationManager::HandleActionInvoked);
		Server_.Connect ("NotificationClosed"_qs,
				[this] (uint id, uint reason) { HandleNotificationClosed (id, ToCloseReason (reason)); });
	}

	bool NotificationManager::CouldNotify (const Entity& e) const
	{
		return !UsableServer_.isEmpty () &&
				e.Mime_ == "x-leechcraft/notification" &&
				!Util::GetNotificationText (e).IsEmpty ();
	}

	namespace
	{
		QImage ToImage (const QVariant& imageVar)
		{
			if (imageVar.canConvert<QPixmap> ())
				return imageVar.value<QPixmap> ()
						.toImage ().convertToFormat (QImage::Format_ARGB32);
			else if (imageVar.canConvert<QImage> ())
				return imageVar.value<QImage> ().convertToFormat (QImage::Format_ARGB32);

			return {};
		}

		Util::Task<QImage> ToImage (Util::NotificationPixmapTask_t pixmap)
		{
			try
			{
				co_return (co_await pixmap).value_or ({}).convertToFormat (QImage::Format_ARGB32);
			}
			catch (const std::exception& e)
			{
				qWarning () << "unable to get the notification pixmap:" << e.what ();
				co_return {};
			}
		}

		constexpr std::chrono::milliseconds LazyImageWaitLimit { 100 };

		constexpr int DefaultTimeoutMs = 5000;

		QString GetIconName (Priority priority)
		{
			switch (priority)
			{
			case Priority::Info:
				return "leechcraft_main"_qs;
			case Priority::Warning:
				return "dialog-warning"_qs;
			case Priority::Critical:
				return "dialog-error"_qs;
			}

			Util::Unreachable ();
		}

		bool IsResident (const QList<Util::NotificationActionHandler::Action>& actions)
		{
			using Handler = Util::NotificationActionHandler;
			return std::ranges::contains (actions, Handler::Afterwards::Keep, &Handler::Action::Afterwards_);
		}
	}

	Util::ContextTask<void> NotificationManager::HandleNotification (const Entity e)
	{
		co_await Util::AddContext { CoroContext_ };

		const Util::NotificationHold hold { e };

		const auto showing = co_await Showing_.Lock ();

		const auto server = UsableServer_;
		if (server.isEmpty ())
			co_return;

		if (!Capabilities_)
		{
			const auto eitherCaps = co_await Server_.Call<QStringList> ("GetCapabilities"_qs);
			if (UsableServer_ != server)
				co_return;

			Util::Visit (eitherCaps,
					[this] (const QStringList& caps) { Capabilities_ = caps; },
					[] (const QDBusError& err) { qWarning () << "unable to query the capabilities:" << err; });
		}

		const auto& caps = Capabilities_.value_or (QStringList {});
		auto actions = Util::NotificationActionHandler::GetActions (e);
		if (!caps.contains ("actions"))
			actions.clear ();

		const auto& header = e.Entity_.toString ();
		const auto& text = Util::GetNotificationText (e);
		const auto& body = caps.contains ("body-markup") ?
				ToBodyMarkup (text, caps.contains ("body-hyperlinks")) :
				Util::ToPlainText (text);

		QStringList fmtActions;
		for (int i = 0; i < actions.size (); ++i)
			fmtActions << QString::number (i) << actions.at (i).Name_;
		const auto isResident = IsResident (actions);

		const auto timeout = e.Additional_.value (EF::NotificationTimeout, DefaultTimeoutMs).toInt ();

		const auto& pixmapVar = e.Additional_ ["NotificationPixmap"];
		const auto lazyPixmap = pixmapVar.value<Util::LazyNotificationPixmap_t> ();
		const auto lazyImage = lazyPixmap ? std::optional { ToImage (lazyPixmap ()) } : std::nullopt;
		const auto imageInTime = lazyImage ?
				co_await Util::WaitFor (*lazyImage, LazyImageWaitLimit) :
				ToImage (pixmapVar);
		if (UsableServer_ != server)
			co_return;

		const auto& icon = GetIconName (e.Additional_ [EF::Priority].value<Priority> ());
		const auto notify = [=, this] (uint replacesId, const QImage& shownImage)
		{
			QVariantMap hints;
			if (!shownImage.isNull ())
				hints ["image-data"] = QVariant::fromValue<ImageHint> (shownImage);
			if (const auto& desktopEntry = QGuiApplication::desktopFileName ();
				!desktopEntry.isEmpty ())
				hints ["desktop-entry"] = desktopEntry;
			if (isResident)
				hints ["resident"] = true;

			return Server_.Call<uint> ("Notify"_qs,
					"LeechCraft"_qs,
					replacesId,
					icon,
					header,
					body,
					fmtActions,
					hints,
					timeout);
		};

		const auto& notificationId = e.Additional_ [EF::NotificationId].toString ();
		const auto eitherId = co_await notify (ServerIds_.value (notificationId), imageInTime.value_or ({}));
		const auto id = co_await Util::WithHandler (eitherId,
				[] (const QDBusError& err) { qWarning () << "unable to show the notification:" << err; });
		if (UsableServer_ != server)
			co_return;

		if (!notificationId.isEmpty ())
			ServerIds_ [notificationId] = id;

		std::exchange (Holds_ [id], hold).Release (Util::NotificationCloseReason::Replaced);

		const auto revision = ++LastRevision_;
		ShownRevisions_ [id] = revision;

		if (actions.isEmpty ())
			CallID2AD_.remove (id);
		else
			CallID2AD_ [id] = { e.Additional_ ["HandlingObject"].value<QObject_ptr> (), actions };

		if (imageInTime)
			co_return;

		[=, this] (this auto) -> Util::ContextTask<void>
		{
			co_await Util::AddContext { CoroContext_ };

			const auto& lateImage = co_await *lazyImage;
			if (ShownRevisions_.value (id) != revision || lateImage.isNull ())
				co_return;

			const auto eitherSameId = co_await notify (id, lateImage);
			co_await Util::WithHandler (eitherSameId,
					[] (const QDBusError& err)
						{ qWarning () << "unable to add the image to the notification:" << err; });
		} ();
	}

	Util::ContextTask<void> NotificationManager::CloseNotification (const QString notificationId)
	{
		co_await Util::AddContext { CoroContext_ };

		const auto showing = co_await Showing_.Lock ();

		const auto id = ServerIds_.value (notificationId);
		if (!id)
			co_return;

		HandleNotificationClosed (id, Util::NotificationCloseReason::Cancelled);
		co_await CloseOnServer (id);
	}

	void NotificationManager::HandleServerChanged (const QString& server)
	{
		CallID2AD_.clear ();
		ServerIds_.clear ();
		ShownRevisions_.clear ();
		Holds_.clear ();
		UsableServer_ = server;
		Capabilities_.reset ();
		if (!server.isEmpty ())
			CheckServer (server);
	}

	Util::ContextTask<void> NotificationManager::CheckServer (QString server)
	{
		co_await Util::AddContext { CoroContext_ };

		const auto reject = [&]
		{
			if (UsableServer_ == server)
				UsableServer_.clear ();
		};

		const auto eitherInfo = co_await Server_.Call<QString, QString, QString, QString> ("GetServerInformation"_qs);
		const auto& [implementation, vendor, serverVersion, versionString] = co_await Util::WithHandler (eitherInfo,
				[&] (const QDBusError& err)
				{
					qWarning () << "unable to query the server information:" << err;
					reject ();
				});
		qDebug () << "using"
				<< implementation
				<< vendor
				<< serverVersion
				<< versionString;

		if (vendor == "LeechCraft")
			reject ();
	}

	void NotificationManager::HandleActionInvoked (uint id, const QString& action)
	{
		const auto pos = CallID2AD_.find (id);
		if (pos == CallID2AD_.end ())
			return;

		bool isNumber = false;
		const auto idx = action.toInt (&isNumber);
		if (!isNumber || idx < 0 || idx >= pos->Actions_.size ())
		{
			qWarning () << "ignoring an action that was not offered:" << action;
			return;
		}

		const auto handler = pos->Handler_;
		const auto closes = pos->Actions_.at (idx).Afterwards_ == Util::NotificationActionHandler::Afterwards::Close;
		const auto isResident = IsResident (pos->Actions_);
		QMetaObject::invokeMethod (this,
				[handler, hold = closes ? TakeHold (id) : Util::NotificationHold {}, idx] mutable
				{
					hold.Release (Util::NotificationCloseReason::Dismissed);
					QMetaObject::invokeMethod (handler.get (),
							"notificationActionTriggered",
							Q_ARG (int, idx));
				},
				Qt::QueuedConnection);
		if (closes && isResident)
			CloseOnServer (id);
	}

	void NotificationManager::HandleNotificationClosed (uint id, Util::NotificationCloseReason reason)
	{
		TakeHold (id).Release (reason);
	}

	Util::NotificationHold NotificationManager::TakeHold (uint id)
	{
		CallID2AD_.remove (id);
		ServerIds_.removeIf ([id] (const auto& item) { return item.value () == id; });
		ShownRevisions_.remove (id);
		return Holds_.take (id);
	}

	Util::ContextTask<void> NotificationManager::CloseOnServer (uint id)
	{
		co_await Util::AddContext { CoroContext_ };

		const auto eitherVoid = co_await Server_.Call<> ("CloseNotification"_qs, id);
		co_await Util::WithHandler (eitherVoid,
				[] (const QDBusError& err) { qWarning () << "unable to close the notification:" << err; });
	}
}
}
