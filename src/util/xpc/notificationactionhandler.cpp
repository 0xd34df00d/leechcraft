/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "notificationactionhandler.h"
#include <utility>
#include <QStringList>
#include "entityconstants.h"

namespace LC::Util
{
	NotificationActionHandler::NotificationActionHandler (Entity& e, QObject*)
	: Entity_ (e)
	{
		Entity_.Additional_ [QStringLiteral ("HandlingObject")] = QVariant::fromValue (QObject_ptr (this));
	}

	void NotificationActionHandler::AddFunction (const QString& name, Callback_t callback, Afterwards afterwards)
	{
		Actions_.push_back ({ { name, afterwards }, std::move (callback) });
		static const auto notificationAction = QStringLiteral ("NotificationActions");
		const QStringList& sl = Entity_.Additional_ [notificationAction].toStringList ();
		Entity_.Additional_ [notificationAction] = sl + QStringList (name);
	}

	void NotificationActionHandler::AddDependentObject (QObject *obj)
	{
		DependentObjects_ << QPointer<QObject> (obj);
	}

	void NotificationActionHandler::notificationActionTriggered (int idx)
	{
		if (std::any_of (DependentObjects_.begin (), DependentObjects_.end (),
				[] (const auto& obj) { return obj.isNull (); }))
			return;

		Actions_.at (idx).second ();
	}

	QList<NotificationActionHandler::Action> NotificationActionHandler::GetActions (const Entity& notification)
	{
		const auto& handlingObject = notification.Additional_ [EF::HandlingObject].value<QObject_ptr> ();
		const auto handler = qobject_cast<const NotificationActionHandler*> (handlingObject.get ());
		if (!handler)
			return {};

		QList<Action> actions;
		actions.reserve (handler->Actions_.size ());
		for (const auto& item : handler->Actions_)
			actions.push_back (item.first);
		return actions;
	}
}
