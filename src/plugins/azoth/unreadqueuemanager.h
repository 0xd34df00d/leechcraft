/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QSet>
#include <QMap>
#include <util/sll/trackingpointer.h>
#include "interfaces/azoth/imessage.h"

namespace LC
{
namespace Azoth
{
	class ICLEntry;

	class MessagesManager;

	class UnreadQueueManager : public QObject
	{
		Q_OBJECT

		QList<QPointer<QObject>> Queue_;
		QSet<Util::TrackingPointer<const IMessage>> UnreadMessages_;

		QMap<QObject*, Util::TrackingPointer<const IMessage>> Entry2FirstUnread_;
	public:
		explicit UnreadQueueManager (const MessagesManager&, QObject* = 0);

		const QObject* GetFirstUnreadMessage (QObject *entryObj) const;

		bool IsMessageRead (QObject*) const;
		void ShowNext ();

		void ClearMessagesForEntry (ICLEntry&);
	signals:
		void messagesCleared (QObject*);
	};
}
}
