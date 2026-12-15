/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "messagesmanager.h"
#include <util/sll/qobjectrefcast.h>
#include "components/util/messages.h"
#include "hooksinstance.h"
#include "entriesmanager.h"

namespace LC::Azoth
{
	MessagesManager::MessagesManager (const EntriesManager& entries, QObject* parent)
	: QObject { parent }
	{
		entries.OnEachEntry (*this,
				[this] (ICLEntry& entry)
				{
					connect (&entry.GetCLEntryEmitter (),
							&Emitters::CLEntry::gotMessage,
							this,
							[this] (QObject *msg) { HandleMessage (qobject_ref_cast<IMessage> (msg)); });
				});
	}

	void MessagesManager::HandleMessage (IMessage& msg)
	{
		if (!msg.OtherPart ())
			return;

		// TODO remove this check when there are no other message types
		if (msg.GetMessageType () != IMessage::Type::MUCMessage && msg.GetMessageType () != IMessage::Type::ChatMessage)
			return;

		// TODO a better hook sequence would be:
		// 1. decrypt (at most one accepts, otherwise error)
		// 2. gate (commutative, so don't care)
		// 3. transform (think Isterique, until fixpoint with iterations limit)
		// 4. observe (might be a final non-hookey signal that chat tabs or chathistory or unread counter or whatnot listens to)

		if (HooksInstance::Instance ().Emit (&Hooks::gotMessage, msg).IsCancelled ())
			return;

		emit HooksInstance::Instance ().gotMessage2 (msg);

		switch (msg.GetDirection ())
		{
		case IMessage::Direction::In:
		{
			const auto isHighlight = IsHighlight (msg);
			emit receivedMessage (msg,
					{
						.IsUnread_ = !HooksInstance::Instance ().Emit (&Hooks::consideringAsUnread, msg).IsCancelled (),
						.IsHighlight_ = isHighlight,
					});
			break;
		}
		case IMessage::Direction::Out:
			if (msg.GetMessageType () == IMessage::Type::ChatMessage)
				emit sentChatMessage (msg);
			else
				emit sentRoomMessage (msg);
			break;
		}
	}
}
