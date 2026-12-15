/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "unreadqueuemanager.h"
#include <QMainWindow>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <util/sll/qobjectrefcast.h>
#include "interfaces/azoth/iclentry.h"
#include "core.h"
#include "chattabsmanager.h"

namespace LC
{
namespace Azoth
{
	UnreadQueueManager::UnreadQueueManager (const MessagesManager& manager, QObject *parent)
	: QObject (parent)
	{
		connect (&manager,
				&MessagesManager::receivedMessage,
				this,
				[this] (const IMessage& msg, const IncomingMessageInfo& info)
				{
					if (!info.IsUnread_)
						return;

					if (const auto entryObj = msg.ParentCLEntry ();
						!Queue_.contains (entryObj))
					{
						Queue_ << entryObj;
						Entry2FirstUnread_ [entryObj] = &msg;
					}
					UnreadMessages_ << &msg;
				});
	}

	const QObject* UnreadQueueManager::GetFirstUnreadMessage (QObject* entryObj) const
	{
		const auto firstUnread = Entry2FirstUnread_.value (entryObj);
		return firstUnread ? firstUnread->GetQObject () : nullptr;
	}

	bool UnreadQueueManager::IsMessageRead (QObject *msgObj) const
	{
		return !UnreadMessages_.contains (qobject_cast<IMessage*> (msgObj));
	}

	void UnreadQueueManager::ShowNext ()
	{
		QObject *entryObj = nullptr;
		while (!Queue_.isEmpty () && !entryObj)
			entryObj = Queue_.takeFirst ();
		if (!entryObj)
			return;

		const auto& entry = qobject_ref_cast<ICLEntry> (entryObj);
		const auto chatWidget = Core::Instance ().GetChatTabsManager ()->OpenChat (entry, true);

		const auto rootWM = Core::Instance ().GetProxy ()->GetRootWindowsManager ();
		const auto idx = rootWM->GetWindowForTab (qobject_cast<ITabWidget*> (chatWidget));
		if (const auto mw = rootWM->GetMainWindow (idx))
		{
			mw->show ();
			mw->raise ();
			mw->activateWindow ();
		}
	}

	void UnreadQueueManager::ClearMessagesForEntry (ICLEntry& entry)
	{
		const auto entryObj = entry.GetQObject ();		// TODO port everything here to `ICLEntry`
		Queue_.removeAll (entryObj);

		for (auto pos = UnreadMessages_.begin (); pos != UnreadMessages_.end (); )
			if (!*pos || (*pos)->ParentCLEntry () == entryObj)
				pos = UnreadMessages_.erase (pos);
			else
				++pos;

		emit messagesCleared (entryObj);
	}
}
}
