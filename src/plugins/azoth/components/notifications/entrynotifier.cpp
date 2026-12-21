/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "entrynotifier.h"
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include "interfaces/azoth/ihaveattention.h"
#include "interfaces/azoth/ihavecontactlocation.h"
#include "components/managers/entriesmanager.h"
#include "components/managers/messagesmanager.h"
#include "notificationsmanager.h"
#include "types.h"

namespace LC::Azoth::Notifications
{
	namespace
	{
		LocationChange MakeEvent (const GeolocationInfo_t& location)
		{
			if (location.isEmpty ())
				return LocationClear {};

			LocationUpdate result {};

			bool lonOk = false;
			bool latOk = false;
			const auto lon = location ["lon"].toDouble (&lonOk);
			const auto lat = location ["lat"].toDouble (&latOk);
			if (lonOk && latOk)
				result.GeoPos_ = LocationUpdate::GeoPos { .Lon_ = lon, .Lat_ = lat };

			const std::array fields
			{
				std::pair { "country"_qs, &LocationUpdate::Country_ },
				std::pair { "region"_qs, &LocationUpdate::Region_ },
				std::pair { "locality"_qs, &LocationUpdate::Locality_ },
				std::pair { "description"_qs, &LocationUpdate::Description_ },
				std::pair { "text"_qs, &LocationUpdate::Text_ },
			};
			for (const auto& [name, ptr] : fields)
				if (const auto& value = location [name].toString ();
					!value.isEmpty ())
					result.*ptr = Util::PlainTextString { value };

			return result;
		}
	}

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

					if (const auto ihcl = entry.GetAs<IHaveContactLocation> ())
						connect (&ihcl->GetContactLocationEmitter (),
								&Emitters::ContactLocation::locationChanged,
								this,
								[&, ihcl] (const QString& variant) { Notifications_.Notify (entry, MakeEvent (ihcl->GetUserLocation (variant))); });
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
