/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "roomclentry.h"
#include <QAction>
#include <QtDebug>
#include <QXmppMucManager.h>
#include <QXmppBookmarkManager.h>
#include <QXmppDiscoveryManager.h>
#include <QXmppUri.h>
#include <interfaces/azoth/iproxyobject.h>
#include <interfaces/azoth/azothutil.h>
#include <util/sll/qobjectrefcast.h>
#include "clientconnectionextensionsmanager.h"
#include "glooxaccount.h"
#include "glooxprotocol.h"
#include "roompublicmessage.h"
#include "roomhandler.h"
#include "roomconfigwidget.h"
#include "util.h"

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	namespace
	{
		auto MakePerms ()
		{
			static const MUCPerms_t map
			{
				{ "role", { "norole", "visitor", "participant", "moderator" } },
				{ "aff", { "outcast", "noaffiliation", "member", "admin", "owner" } }
			};

			return map;
		}

		auto MakeRole2Str ()
		{
			static const QMap<QXmppMucItem::Role, QByteArray> map
			{
				{ QXmppMucItem::NoRole, "norole" },
				{ QXmppMucItem::VisitorRole, "visitor" },
				{ QXmppMucItem::ParticipantRole, "participant" },
				{ QXmppMucItem::ModeratorRole, "moderator" }
			};

			return map;
		}

		auto MakeAff2Str ()
		{
			static const QMap<QXmppMucItem::Affiliation, QByteArray> map
			{
				{ QXmppMucItem::OutcastAffiliation, "outcast" },
				{ QXmppMucItem::NoAffiliation, "noaffiliation" },
				{ QXmppMucItem::MemberAffiliation, "member" },
				{ QXmppMucItem::AdminAffiliation, "admin" },
				{ QXmppMucItem::OwnerAffiliation, "owner" }
			};

			return map;
		}

		auto MakeTranslations ()
		{
			static const QMap<QByteArray, QString> map
			{
				{ "role", RoomCLEntry::tr ("Role") },
				{ "aff", RoomCLEntry::tr ("Affiliation") },
				{ "norole", RoomCLEntry::tr ("Kicked") },
				{ "visitor", RoomCLEntry::tr ("Visitor") },
				{ "participant", RoomCLEntry::tr ("Participant") },
				{ "moderator", RoomCLEntry::tr ("Moderator") },
				{ "outcast", RoomCLEntry::tr ("Banned") },
				{ "noaffiliation", RoomCLEntry::tr ("None") },
				{ "member", RoomCLEntry::tr ("Member") },
				{ "admin", RoomCLEntry::tr ("Admin") },
				{ "owner", RoomCLEntry::tr ("Owner") }
			};

			return map;
		}
	}

	RoomCLEntry::RoomCLEntry (RoomHandler *rh, bool isAutojoined, GlooxAccount *account)
	: QObject (rh)
	, IsAutojoined_ (isAutojoined)
	, Account_ (account)
	, RH_ (rh)
	, Perms_ (MakePerms ())
	, Role2Str_ (MakeRole2Str ())
	, Aff2Str_ (MakeAff2Str ())
	, Translations_ (MakeTranslations ())
	{
		connect (&Account_->GetAccountEmitter (),
				&Emitters::Account::statusChanged,
				this,
				[this] (const EntryStatus& status) { emit Emitter_.statusChanged (status, {}); });

		connect (&Account_->GetClientConnection ()->Exts ().Get<QXmppBookmarkManager> (),
				SIGNAL (bookmarksReceived (QXmppBookmarkSet)),
				this,
				SLOT (handleBookmarks (QXmppBookmarkSet)));
	}

	RoomHandler* RoomCLEntry::GetRoomHandler () const
	{
		return RH_;
	}

	QObject* RoomCLEntry::GetQObject ()
	{
		return this;
	}

	GlooxAccount* RoomCLEntry::GetParentAccount () const
	{
		return Account_;
	}

	ICLEntry::Features RoomCLEntry::GetEntryFeatures () const
	{
		return FSessionEntry;
	}

	ICLEntry::EntryType RoomCLEntry::GetEntryType () const
	{
		return EntryType::MUC;
	}

	Util::PlainTextString RoomCLEntry::GetEntryName () const
	{
		const auto& bmManager = Account_->GetClientConnection ()->Exts ().Get<QXmppBookmarkManager> ();
		for (const auto& bm : bmManager.bookmarks ().conferences ())
			if (bm.jid () == RH_->GetRoomJid () && !bm.name ().isEmpty ())
				return Util::PlainTextString { bm.name () };

		return Util::PlainTextString { RH_->GetRoomJid () };
	}

	void RoomCLEntry::SetEntryName (const QString&)
	{
	}

	std::optional<EntryPersistentId> RoomCLEntry::GetPersistentId () const
	{
		return EntryPersistentId::FromString (RH_->GetRoomJid ());
	}

	EntryConventionalId RoomCLEntry::GetConventionalId () const
	{
		return EntryConventionalId::FromString (RH_->GetRoomJid ());
	}

	std::optional<QUrl> RoomCLEntry::GetEntryUrl () const
	{
		QXmppUri uri;
		uri.setJid (RH_->GetRoomJid ());
		uri.setQuery (QXmpp::Uri::Join {});
		return QUrl { uri.toString (), QUrl::StrictMode };
	}

	QStringList RoomCLEntry::Groups () const
	{
		return { tr ("Multiuser chatrooms") };
	}

	void RoomCLEntry::SetGroups (const QStringList&)
	{
	}

	QStringList RoomCLEntry::Variants () const
	{
		return { {} };
	}

	void RoomCLEntry::SendMessage (const OutgoingMessage& message)
	{
		new RoomPublicMessage (message, this);
	}

	QList<IMessage*> RoomCLEntry::GetAllMessages () const
	{
		return AllMessages_;
	}

	void RoomCLEntry::PurgeMessages (const QDateTime& before)
	{
		AzothUtil::StandardPurgeMessages (AllMessages_, before);
	}

	void RoomCLEntry::SetChatPartState (ChatPartState, const QString&)
	{
	}

	EntryStatus RoomCLEntry::GetStatus (const QString&) const
	{
		return Account_->GetState ();
	}

	QList<QAction*> RoomCLEntry::GetActions () const
	{
		QList<QAction*> result;
		RoomParticipantEntry *self = RH_->GetSelf ();
		if (self &&
				self->GetRole () == QXmppMucItem::VisitorRole)
		{
			if (!ActionRequestVoice_)
			{
				ActionRequestVoice_ = new QAction (tr ("Request voice"),
						RH_);
				connect (ActionRequestVoice_,
						SIGNAL (triggered ()),
						RH_,
						SLOT (requestVoice ()));
			}

			result << ActionRequestVoice_;
		}
		return result;
	}

	void RoomCLEntry::ShowInfo ()
	{
	}

	QMap<QString, QVariant> RoomCLEntry::GetClientInfo (const QString&) const
	{
		return QMap<QString, QVariant> ();
	}

	void RoomCLEntry::MarkMsgsRead ()
	{
		Account_->GetParentProtocol ()->GetProxyObject ()->MarkMessagesAsRead (this);
	}

	void RoomCLEntry::ChatTabClosed ()
	{
	}

	const ICLEntry& RoomCLEntry::AsCLEntry () const
	{
		return *this;
	}

	IMUCEntry::MUCFeatures RoomCLEntry::GetMUCFeatures () const
	{
		return MUCFCanBeConfigured | MUCFCanInvite | MUCFCanInviteByAddress;
	}

	Util::PlainTextString RoomCLEntry::GetMUCSubject () const
	{
		return RH_->GetSubject ();
	}

	bool RoomCLEntry::CanChangeSubject () const
	{
		return true;
	}

	void RoomCLEntry::SetMUCSubject (const QString& subj)
	{
		RH_->SetSubject (subj);
	}

	QList<ICLEntry*> RoomCLEntry::GetParticipants ()
	{
		return RH_->GetParticipants ();
	}

	bool RoomCLEntry::IsAutojoined () const
	{
		return IsAutojoined_;
	}

	void RoomCLEntry::Join ()
	{
		RH_->Join ();
	}

	void RoomCLEntry::Leave (const QString& msg)
	{
		RH_->Leave (msg);
	}

	QString RoomCLEntry::GetNick () const
	{
		return RH_->GetOurNick ();
	}

	void RoomCLEntry::SetNick (const QString& nick)
	{
		RH_->SetOurNick (nick);
	}

	QString RoomCLEntry::GetGroupName () const
	{
		return tr ("%1 participants").arg (RH_->GetRoomJid ());
	}

	QVariantMap RoomCLEntry::GetIdentifyingData () const
	{
		QVariantMap result;
		const QStringList& list = RH_->GetRoomJid ().split ('@', Qt::SkipEmptyParts);
		const QString& room = list.at (0);
		const QString& server = list.value (1);
		result ["HumanReadableName"] = QString ("%2@%3 (%1)")
				.arg (GetNick ())
				.arg (room)
				.arg (server);
		result ["Nick"] = GetNick ();
		result ["Room"] = room;
		result ["Server"] = server;
		return result;
	}

	QString RoomCLEntry::GetRealId (const ICLEntry& obj) const
	{
		const auto& entry = dynamic_cast<const RoomParticipantEntry&> (obj);
		return ClientConnection::Split (entry.GetRealJid ()).Bare_;
	}

	IMUCEntry::InviteCheckResult_t RoomCLEntry::CanInvite (const ICLEntry& entry) const
	{
		if (qobject_cast<const EntryBase*> (entry.GetQObject ()))
			return MightInvite;
		return CannotInvite::UnsupportedEntryType;
	}

	void RoomCLEntry::InviteToMUC (ICLEntry& entry, const QString& msg)
	{
		InviteToMUC (qobject_ref_cast<EntryBase> (entry.GetQObject ()).GetJid (), msg);
	}

	void RoomCLEntry::InviteToMUC (const QString& address, const QString& msg)
	{
		RH_->GetRoom ()->sendInvitation (address, msg);
	}

	MUCPerms_t RoomCLEntry::GetPossiblePerms () const
	{
		return Perms_;
	}

	MUCPerms_t RoomCLEntry::GetPerms (const ICLEntry& participant) const
	{
		MUCPerms_t result;
		const auto& entry = dynamic_cast<const RoomParticipantEntry&> (participant);
		if (entry.GetRole () != QXmppMucItem::UnspecifiedRole)
			result ["role"] << Role2Str_.value (entry.GetRole (), "invalid");
		if (entry.GetAffiliation () != QXmppMucItem::UnspecifiedAffiliation)
			result ["aff"] << Aff2Str_.value (entry.GetAffiliation (), "invalid");
		return result;
	}

	std::pair<QByteArray, QByteArray> RoomCLEntry::GetKickPerm () const
	{
		return { "role", Role2Str_ [QXmppMucItem::Role::NoRole] };
	}

	std::pair<QByteArray, QByteArray> RoomCLEntry::GetBanPerm () const
	{
		return { "aff", Aff2Str_ [QXmppMucItem::Affiliation::OutcastAffiliation] };
	}

	QByteArray RoomCLEntry::GetAffName (const ICLEntry& part) const
	{
		return Aff2Str_ [dynamic_cast<const RoomParticipantEntry&> (part).GetAffiliation ()];
	}

	namespace
	{
		bool MayChange (QXmppMucItem::Role ourRole,
				QXmppMucItem::Affiliation ourAff,
				const RoomParticipantEntry& entry,
				QXmppMucItem::Role newRole)
		{
			const auto aff = entry.GetAffiliation ();
			const auto role = entry.GetRole ();

			if (role == QXmppMucItem::UnspecifiedRole ||
					ourRole == QXmppMucItem::UnspecifiedRole ||
					newRole == QXmppMucItem::UnspecifiedRole ||
					aff == QXmppMucItem::UnspecifiedAffiliation ||
					ourAff == QXmppMucItem::UnspecifiedAffiliation)
				return false;

			if (ourRole != QXmppMucItem::ModeratorRole)
				return false;

			if (ourAff < aff)
				return false;

			return true;
		}

		bool MayChange (QXmppMucItem::Role,
				QXmppMucItem::Affiliation ourAff,
				const RoomParticipantEntry& entry,
				QXmppMucItem::Affiliation aff)
		{
			if (ourAff < QXmppMucItem::AdminAffiliation)
				return false;

			if (ourAff == QXmppMucItem::OwnerAffiliation)
				return true;

			const auto partAff = entry.GetAffiliation ();
			if (partAff >= ourAff)
				return false;

			if (aff >= QXmppMucItem::AdminAffiliation)
				return false;

			return true;
		}
	}

	bool RoomCLEntry::MayChangePerm (const ICLEntry& participant,
			const QByteArray& permClass, const QByteArray& perm) const
	{
		const auto& entry = dynamic_cast<const RoomParticipantEntry&> (participant);

		const auto ourRole = RH_->GetSelf ()->GetRole ();
		const auto ourAff = RH_->GetSelf ()->GetAffiliation ();

		if (permClass == "role")
			return MayChange (ourRole, ourAff, entry, Role2Str_.key (perm));
		if (permClass == "aff")
			return MayChange (ourRole, ourAff, entry, Aff2Str_.key (perm));

		qWarning () << "unknown perm class" << permClass;
		return false;
	}

	void RoomCLEntry::SetPerm (ICLEntry& participant,
			const QByteArray& permClass,
			const QByteArray& perm,
			const QString& reason)
	{
		const auto& entry = dynamic_cast<const RoomParticipantEntry&> (participant);
		if (permClass == "role")
			RH_->SetRole (entry, Role2Str_.key (perm), reason);
		else if (permClass == "aff")
			RH_->SetAffiliation (entry, Aff2Str_.key (perm), reason);
		else
			qWarning () << "unknown perm class" << permClass;
	}

	void RoomCLEntry::TrySetPerm (const QString& userId,
			const QByteArray& permClass,
			const QByteArray& targetPerm,
			const QString& reason)
	{
		QXmppMucItem item;
		if (permClass == "role")
			item.setRole (Role2Str_.key (targetPerm));
		else if (permClass == "aff")
			item.setAffiliation (Aff2Str_.key (targetPerm));
		else
			return;

		item.setJid (userId);
		item.setReason (reason);

		Account_->GetClientConnection ()->Update (item, RH_->GetRoomJid ());
	}

	bool RoomCLEntry::IsLessByPerm (const ICLEntry& p1, const ICLEntry& p2) const
	{
		const auto& e1 = dynamic_cast<const RoomParticipantEntry&> (p1);
		const auto& e2 = dynamic_cast<const RoomParticipantEntry&> (p2);
		return e1.GetRole () < e2.GetRole ();
	}

	bool RoomCLEntry::IsMultiPerm (const QByteArray&) const
	{
		return false;
	}

	Util::PlainTextString RoomCLEntry::GetUserString (const QByteArray& id) const
	{
		return Util::PlainTextString { Translations_.value (id, QString::fromUtf8 (id)) };
	}

	QWidget* RoomCLEntry::GetConfigurationWidget ()
	{
		return new RoomConfigWidget (this);
	}

	void RoomCLEntry::AcceptConfiguration (QWidget *w)
	{
		RoomConfigWidget *cfg = qobject_cast<RoomConfigWidget*> (w);
		if (!cfg)
		{
			qWarning () << Q_FUNC_INFO
					<< "unable to cast"
					<< w
					<< "to RoomConfigWidget";
			return;
		}

		cfg->accept ();
	}

	bool RoomCLEntry::CanSendDirectedStatusNow (const QString&)
	{
		return true;
	}

	void RoomCLEntry::SendDirectedStatus (const EntryStatus& state, const QString&)
	{
		auto conn = Account_->GetClientConnection ();

		auto pres = XooxUtil::StatusToPresence (state.State_,
				state.StatusString_, conn->GetLastState ().Priority_);

		pres.setTo (RH_->GetRoomJid ());

		const auto discoMgr = conn->GetClient ()->findExtension<QXmppDiscoveryManager> ();
		pres.setCapabilityHash ("sha-1");
		pres.setCapabilityNode (discoMgr->clientCapabilitiesNode ());
		pres.setCapabilityVer (discoMgr->capabilities ().verificationString ());
		conn->GetClient ()->sendPacket (pres);
	}

	void RoomCLEntry::MoveMessages (const RoomParticipantEntry_ptr& from, const RoomParticipantEntry_ptr& to)
	{
		for (const auto msgFace : AllMessages_)
		{
			const auto msg = qobject_cast<RoomPublicMessage*> (msgFace->GetQObject ());
			if (msg->OtherPart () == from.get ())
				msg->SetParticipantEntry (to);
		}
	}

	void RoomCLEntry::HandleMessage (RoomPublicMessage *msg)
	{
		AllMessages_ << msg;
		emit Emitter_.gotMessage (msg);
	}

	void RoomCLEntry::handleBookmarks (const QXmppBookmarkSet& set)
	{
		for (const auto& bm : set.conferences ())
			if (bm.jid () == RH_->GetRoomJid () && !bm.name ().isEmpty ())
			{
				emit Emitter_.nameChanged (Util::PlainTextString { bm.name () });
				break;
			}
	}
}
}
}
