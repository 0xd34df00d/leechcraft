/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "roomparticipantentry.h"
#include <QAction>
#include <QtDebug>
#include <QXmppMucManager.h>
#include "glooxaccount.h"
#include "roompublicmessage.h"
#include "glooxmessage.h"
#include "roomhandler.h"
#include "roomclentry.h"
#include "avatarsstorage.h"

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	namespace
	{
		EntryConventionalId MakeParticipantId (const RoomHandler& rh, const QString& nick)
		{
			return EntryConventionalId::FromString (rh.GetRoomJid () + '/' + nick);
		}
	}

	RoomParticipantEntry::RoomParticipantEntry (const QString& nick,
			RoomHandler *rh, GlooxAccount *account)
	: EntryBase { account }
	, Nick_ { nick }
	, ConventionalId_ { MakeParticipantId (*rh, nick) }
	, RoomHandler_ { rh }
	{
	}

	ICLEntry* RoomParticipantEntry::GetParentCLEntry () const
	{
		return RoomHandler_->GetCLEntry ();
	}

	ICLEntry::Features RoomParticipantEntry::GetEntryFeatures () const
	{
		return FSessionEntry;
	}

	ICLEntry::EntryType RoomParticipantEntry::GetEntryType () const
	{
		return EntryType::PrivateChat;
	}

	Util::PlainTextString RoomParticipantEntry::GetEntryName () const
	{
		return Util::PlainTextString { Nick_ };
	}

	void RoomParticipantEntry::SetEntryName (const QString& nick)
	{
		const auto oldId = GetGlobalConventionalId ();

		Nick_ = nick;
		ConventionalId_ = MakeParticipantId (*RoomHandler_, nick);
		emit Account_->GetAccountEmitter ().conventionalIdChanged (oldId, GetGlobalConventionalId (), *this);
		emit Emitter_.nameChanged (Util::PlainTextString { Nick_ });
	}

	std::optional<EntryPersistentId> RoomParticipantEntry::GetPersistentId () const
	{
		return {};
	}

	EntryConventionalId RoomParticipantEntry::GetConventionalId () const
	{
		return ConventionalId_;
	}

	QStringList RoomParticipantEntry::Groups () const
	{
		return QStringList (RoomHandler_->GetCLEntry ()->GetGroupName ());
	}

	void RoomParticipantEntry::SetGroups (const QStringList&)
	{
	}

	QStringList RoomParticipantEntry::Variants () const
	{
		return { {} };
	}

	void RoomParticipantEntry::SendMessage (const OutgoingMessage& message)
	{
		auto withNick = message;
		withNick.Variant_ = Nick_;
		const auto obj = new GlooxMessage (withNick, RoomHandler_->GetRoomJid (), Account_->GetClientConnection ().get ());
		AllMessages_ << obj;
		Account_->SendMessage (*obj);
		emit Emitter_.gotMessage (obj);
	}

	QString RoomParticipantEntry::GetJid () const
	{
		return RoomHandler_->GetRoomJid () + "/" + Nick_;
	}

	QString RoomParticipantEntry::GetRealJid () const
	{
		return RoomHandler_->GetRoom ()->
				participantPresence (GetJid ()).mucItem ().jid ();
	}

	QString RoomParticipantEntry::GetNick () const
	{
		return Nick_;
	}

	namespace
	{
		template<typename T>
		void MergeMessages (QList<T*>& ourMessages, const QList<T*>& otherMessages)
		{
			const auto size = ourMessages.size ();
			ourMessages += otherMessages;
			std::inplace_merge (ourMessages.begin (),
					ourMessages.begin () + size,
					ourMessages.end (),
					[] (T *msg1, T *msg2) { return msg1->GetDateTime () < msg2->GetDateTime (); });
		}
	}

	void RoomParticipantEntry::StealMessagesFrom (RoomParticipantEntry *other)
	{
		if (other->AllMessages_.isEmpty ())
			return;

		for (auto msg : other->AllMessages_)
			msg->SetVariant (Nick_);

		MergeMessages (AllMessages_, other->AllMessages_);
		other->AllMessages_.clear ();

		if (other->HasUnreadMsgs ())
		{
			for (auto msg : other->UnreadMessages_)
				emit Emitter_.gotMessage (msg);

			MergeMessages (UnreadMessages_, other->UnreadMessages_);
		}
	}

	QXmppMucItem::Affiliation RoomParticipantEntry::GetAffiliation () const
	{
		return Affiliation_;
	}

	void RoomParticipantEntry::SetAffiliation (QXmppMucItem::Affiliation aff)
	{
		Affiliation_ = aff;
	}

	QXmppMucItem::Role RoomParticipantEntry::GetRole () const
	{
		return Role_;
	}

	void RoomParticipantEntry::SetRole (QXmppMucItem::Role role)
	{
		Role_ = role;
	}
}
}
}
