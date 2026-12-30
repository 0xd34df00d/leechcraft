/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QObject>
#include <QHash>
#include <QStringList>
#include <interfaces/structures.h>
#include <util/dbus/async.h>
#include <util/threads/coro/taskfwd.h>
#include <util/threads/coro/corocontext.h>
#include <util/threads/coro/coromutex.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/notificationclose.h>

namespace LC
{
namespace Sysnotify
{
	class NotificationManager : public QObject
	{
		Q_OBJECT

		Util::DBus::EndpointWithSignals Server_;
		QString UsableServer_;
		std::optional<QStringList> Capabilities_;

		struct ActionData
		{
			QObject_ptr Handler_;
			QList<Util::NotificationActionHandler::Action> Actions_;
		};
		QMap<uint, ActionData> CallID2AD_;

		Util::CoroMutex Showing_;

		QHash<QString, uint> ServerIds_;

		quint64 LastRevision_ = 0;
		QHash<uint, quint64> ShownRevisions_;

		QHash<uint, Util::NotificationHold> Holds_;
	public:
		NotificationManager (QObject* = 0);

		bool CouldNotify (const Entity&) const;
		Util::ContextTask<void> HandleNotification (Entity);
		Util::ContextTask<void> CloseNotification (QString notificationId);
	private:
		void HandleServerChanged (const QString&);
		Util::ContextTask<void> CheckServer (QString);
		void HandleActionInvoked (uint, const QString&);
		void HandleNotificationClosed (uint, Util::NotificationCloseReason);
		Util::NotificationHold TakeHold (uint id);
		Util::ContextTask<void> CloseOnServer (uint id);

		LC_CORO_CONTEXT
	};
}
}
