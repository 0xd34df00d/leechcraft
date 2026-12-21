/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "entrynotifier.h"
#include <util/sll/qobjectrefcast.h>
#include "interfaces/azoth/ihaveattention.h"
#include "components/managers/entriesmanager.h"
#include "components/managers/messagesmanager.h"
#include "notificationsmanager.h"
#include "types.h"

namespace LC::Azoth::Notifications
{
	EntryNotifier::EntryNotifier (const EntriesManager& entries,
			const MessagesManager& messages,
			NotificationsManager& notifications,
			QObject* parent)
	: QObject { parent }
	, Notifications_ { notifications }
	{
		connect (&messages,
				&MessagesManager::receivedMessage,
				this,
				&EntryNotifier::HandleMessage);

		entries.OnEachEntry (*this,
				[this] (ICLEntry& entry)
				{
					if (const auto iha = entry.GetAs<IHaveAttention> ())
						connect (&iha->GetAttentionEmitter (),
								&Emitters::Attention::attentionDrawn,
								this,
								[&] (const auto& text) { Notifications_.Notify (entry, AttentionRequest { text }); });
				});
	}

	namespace
	{
		ICLEntry& GetConversation (const IMessage& msg)
		{
			const auto ptr = msg.GetMessageType () == IMessage::Type::MUCMessage ?
					msg.ParentCLEntry () :
					msg.OtherPart ();
			return qobject_ref_cast<ICLEntry> (ptr);
		}

		IncomingMessage::Kind GetMessageKind (const IMessage& msg, const IncomingMessageInfo& info)
		{
			if (msg.GetMessageType () == IMessage::Type::ChatMessage)
				return IncomingMessage::Kind::Chat;

			return info.IsHighlight_ ? IncomingMessage::Kind::MucHighlight : IncomingMessage::Kind::Muc;
		}
	}

	void EntryNotifier::HandleMessage (const IMessage& msg, const IncomingMessageInfo& info)
	{
		if (!info.IsUnread_)
			return;

		Notifications_.Notify (GetConversation (msg),
				{
					.Actor_ = qobject_ref_cast<ICLEntry> (msg.OtherPart ()),
					.Message_ = Util::PlainTextString { msg.GetBody () },
					.Kind_ = GetMessageKind (msg, info),
				});
	}
}
