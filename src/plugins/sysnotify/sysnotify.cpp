/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sysnotify.h"
#include <QIcon>
#include <interfaces/entitytesthandleresult.h>
#include <util/threads/coro/context.h>
#include <util/xpc/entityconstants.h>
#include "notificationmanager.h"

namespace LC
{
namespace Sysnotify
{
	void Plugin::Init (ICoreProxy_ptr)
	{
		Manager_ = std::make_shared<NotificationManager> ();
	}

	void Plugin::SecondInit ()
	{
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.Sysnotify";
	}

	void Plugin::Release ()
	{
		Manager_.reset ();
	}

	QString Plugin::GetName () const
	{
		return "Sysnotify";
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Notifies about LeechCraft events via Desktop Notifications.");
	}

	QIcon Plugin::GetIcon () const
	{
		return QIcon ();
	}

	EntityTestHandleResult Plugin::CouldHandle (const Entity& e) const
	{
		const bool could = Manager_ && (e.Mime_ == Mimes::NotificationClose || Manager_->CouldNotify (e));
		return EntityTestHandleResult { could ?
					EntityTestHandleResult::PHigh :
					EntityTestHandleResult::PNone };
	}

	void Plugin::Handle (Entity e)
	{
		if (e.Mime_ == Mimes::NotificationClose)
			Manager_->CloseNotification (e.Entity_.toString ());
		else
			Manager_->HandleNotification (e);
	}
}
}

LC_EXPORT_PLUGIN (leechcraft_sysnotify, LC::Sysnotify::Plugin);
