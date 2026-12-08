/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <functional>
#include <QObject>
#include <QPointer>
#include <interfaces/structures.h>
#include "xpcconfig.h"

namespace LC::Util
{
	/** @brief Aids in adding actions to notifications.
	 *
	 * This class is used to easily add actions to notification entities
	 * created via MakeNotification() or MakeAN() functions. The usage is
	 * quite simple and best illustrated by an example:
	 * \code
		auto e = Util::MakeNotification ("Header", "Title", PInfo_);
		auto nah = new Util::NotificationActionHandler (e);
		nah->AddFunction ("Open file", [fileURL] () { QDesktopServices::openUrl (fileURL); });
	   \endcode
	 *
	 * The entity this handler is created upon takes ownership of the
	 * object, so when the last instance of the entity is destroyed this
	 * object is destroyed itself. The object should \em never be
	 * explicitly deleted.
	 *
	 * Some actions don't make sense if some other object is destroyed
	 * after emitting the entity but before the user has reacted to the
	 * event. For example, a user in an IRC channel writes to us a
	 * message then leaves. In this case the "Reply" action will be
	 * invalid and useless.
	 *
	 * To avoid this NotificationActionHandler supports dependent objects
	 * — objects whose destruction will render its actions useless.
	 * Dependent objects are added via the AddDependentObject() method
	 * and their lifetime is tracked automatically.
	 *
	 * @note Only one handler can be created on an entity. If multiple
	 * handlers are created, the last one is used.
	 *
	 * @sa MakeNotification(), MakeAN().
	 */
	class NotificationActionHandler : public QObject
	{
		Q_OBJECT

		Entity& Entity_;
	public:
		/** @brief Type of functions used as actions in the handler.
		 */
		using Callback_t = std::function<void ()>;

		/** @brief What becomes of a notification once one of its actions is triggered.
		 */
		enum class Afterwards
		{
			Close,
			Keep,
		};

		/** @brief Describes an action to whatever shows the notification.
		 */
		struct Action
		{
			QString Name_;
			Afterwards Afterwards_;
		};
	private:
		QList<std::pair<Action, Callback_t>> Actions_;

		QList<QPointer<QObject>> DependentObjects_;
	public:
		/** @brief Creates the handler on the given \em entity.
		 *
		 * The entity takes the ownership of the handler.
		 *
		 * @param[in] entity The entity to add actions to.
		 */
		UTIL_XPC_API explicit NotificationActionHandler (Entity& entity, QObject* = nullptr);

		/** @brief Adds an action with the given name.
		 *
		 * This function adds an action to this entity. It will be shown
		 * under the given \em name to the user, and when the user
		 * selects it, \em action will be invoked.
		 *
		 * @param[in] name The human-readable name of the action.
		 * @param[in] action The functor to invoke when the user selects
		 * the action.
		 * @param[in] afterwards What becomes of the notification once the action
		 * is triggered.
		 */
		UTIL_XPC_API void AddFunction (const QString& name, Callback_t action,
				Afterwards afterwards = Afterwards::Close);

		/** @brief Adds an object as a dependent object.
		 *
		 * @param[in] object The object actions in this handler depend upon.
		 */
		UTIL_XPC_API void AddDependentObject (QObject *object);

		/** @brief Returns the actions added to `notification` through a handler.
		 *
		 * The position of an action in the list is the index it is
		 * triggered with.
		 */
		UTIL_XPC_API static QList<Action> GetActions (const Entity& notification);
	public slots:
		void notificationActionTriggered (int);
	};
}
