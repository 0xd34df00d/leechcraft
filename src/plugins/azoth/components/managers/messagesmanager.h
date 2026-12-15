/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>

namespace LC::Azoth
{
	class ICLEntry;
	class IMessage;

	class EntriesManager;

	struct IncomingMessageInfo
	{
		bool IsUnread_;
		bool IsHighlight_;
	};

	class MessagesManager : public QObject
	{
		Q_OBJECT
	public:
		explicit MessagesManager (const EntriesManager&, QObject* = nullptr);
	private:
		void HandleMessage (IMessage&);
	signals:
		void receivedMessage (const IMessage&, const IncomingMessageInfo&);
		void sentChatMessage (const IMessage&);
		void sentRoomMessage (const IMessage&);
	};
}
