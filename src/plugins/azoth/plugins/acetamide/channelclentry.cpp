/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011 Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "channelclentry.h"
#include <util/sll/prelude.h>
#include <util/sll/qtutil.h>
#include <util/sll/statichash.h>
#include <interfaces/azoth/iproxyobject.h>
#include <interfaces/azoth/azothutil.h>
#include "channelhandler.h"
#include "channelpublicmessage.h"
#include "ircmessage.h"
#include "ircaccount.h"
#include "channelconfigwidget.h"
#include "channelsmanager.h"

namespace LC::Azoth::Acetamide
{
	namespace
	{
		using Util::KVPair;
		using namespace std::literals::string_view_literals;

		constexpr uint64_t ShortHash (std::string_view view)
		{
			return (view [0] << 8) + view [1];
		}

		constexpr auto Str2Management = Util::MakeStringHash<ChannelManagment> (
					KVPair { "kick", ChannelManagment::Kick },
					KVPair { "ban_by_name", ChannelManagment::BanByName },
					KVPair { "ban_by_user_and_domain", ChannelManagment::BanByDomain },
					KVPair { "ban_by_domain", ChannelManagment::BanByUserAndDomain },
					KVPair { "kick_and_ban", ChannelManagment::KickAndBan }
				);

		constexpr auto Str2Role = Util::MakeHash<std::string_view, ChannelRole, &ShortHash> (
					KVPair { "participant", ChannelRole::Participant,  },
					KVPair { "voiced", ChannelRole::Voiced,  },
					KVPair { "halfoperator", ChannelRole::HalfOperator },
					KVPair { "operator", ChannelRole::Operator },
					KVPair { "administrator", ChannelRole::Admin },
					KVPair { "owner", ChannelRole::Owner }
				);

		constexpr auto Role2Str = std::to_array ({
					"participant",
					"voiced",
					"halfoperator",
					"operator",
					"administrator",
					"owner"
				});

		constexpr auto Aff2Str = std::to_array ({ "noaffiliation", "member", "admin", "admin", "admin", "owner" });
	}

	ChannelCLEntry::ChannelCLEntry (ChannelHandler *handler)
	: ICH_ { handler }
	, Perms_
		{
			{ "permclass_managment", { "kick", "ban_by_name", "ban_by_user_and_domain", "ban_by_domain", "kick_and_ban" } },
			{ "permclass_role", { "participant" } },
		}
	{
		const auto& iSupport = ICH_->GetChannelsManager ()->GetISupport ();
		const auto& roles = iSupport ["PREFIX"].toByteArray ().split (')').value (0);
		for (int i = roles.length () - 1; i >= 1; --i)
		{
			ChannelRole role {};
			switch (roles.at (i))
			{
			case 'v':
				role = ChannelRole::Voiced;
				break;
			case 'h':
				role = ChannelRole::HalfOperator;
				break;
			case 'o':
				role = ChannelRole::Operator;
				break;
			case 'a':
				role = ChannelRole::Admin;
				break;
			case 'q':
				role = ChannelRole::Owner;
				break;
			default:
				continue;
			}
			Perms_ ["permclass_role"] << Role2Str [role];
		}
	}

	ChannelCLEntry::~ChannelCLEntry ()
	{
		qDeleteAll (AllMessages_);
	}

	ChannelHandler* ChannelCLEntry::GetChannelHandler () const
	{
		return ICH_;
	}

	QObject* ChannelCLEntry::GetQObject ()
	{
		return this;
	}

	IAccount* ChannelCLEntry::GetParentAccount () const
	{
		return ICH_->GetChannelsManager ()->GetAccount ();
	}

	ICLEntry::Features ChannelCLEntry::GetEntryFeatures () const
	{
		return FSessionEntry;
	}

	ICLEntry::EntryType ChannelCLEntry::GetEntryType () const
	{
		return EntryType::MUC;
	}

	Util::PlainTextString ChannelCLEntry::GetEntryName () const
	{
		return Util::PlainTextString { ICH_->GetChannelId () };
	}

	void ChannelCLEntry::SetEntryName (const QString&)
	{
	}

	std::optional<EntryPersistentId> ChannelCLEntry::GetPersistentId () const
	{
		return EntryPersistentId::FromString (ICH_->GetChannelsManager ()->GetServerId () + '/' + ICH_->GetChannelId ());
	}

	EntryConventionalId ChannelCLEntry::GetConventionalId () const
	{
		return EntryConventionalId::FromString (ICH_->GetChannelsManager ()->GetServerId () + '/' + ICH_->GetChannelId ());
	}

	QStringList ChannelCLEntry::Groups () const
	{
		return { tr ("Channels") };
	}

	void ChannelCLEntry::SetGroups (const QStringList&)
	{
	}

	QStringList ChannelCLEntry::Variants () const
	{
		return { {} };
	}

	void ChannelCLEntry::SendMessage (const OutgoingMessage& message)
	{
		new ChannelPublicMessage { message, this };
	}

	QList<IMessage*> ChannelCLEntry::GetAllMessages () const
	{
		return AllMessages_;
	}

	void ChannelCLEntry::PurgeMessages (const QDateTime& before)
	{
		AzothUtil::StandardPurgeMessages (AllMessages_, before);
	}

	void ChannelCLEntry::SetChatPartState (ChatPartState, const QString&)
	{
	}

	QList<QAction*> ChannelCLEntry::GetActions () const
	{
		return {};
	}

	QMap<QString, QVariant> ChannelCLEntry::GetClientInfo (const QString&) const
	{
		return {};
	}

	void ChannelCLEntry::MarkMsgsRead ()
	{
		ICH_->GetChannelsManager ()->GetAccount ()->GetParentProtocol ()->GetProxyObject ()->MarkMessagesAsRead (this);
	}

	void ChannelCLEntry::ChatTabClosed ()
	{
	}

	QString ChannelCLEntry::GetRealId (const ICLEntry&) const
	{
		return {};
	}

	EntryStatus ChannelCLEntry::GetStatus (const QString&) const
	{
		return { SOnline, {} };
	}

	void ChannelCLEntry::ShowInfo ()
	{
	}

	const ICLEntry& ChannelCLEntry::AsCLEntry () const
	{
		return *this;
	}

	IMUCEntry::MUCFeatures ChannelCLEntry::GetMUCFeatures () const
	{
		return MUCFCanHaveSubject;
	}

	Util::PlainTextString ChannelCLEntry::GetMUCSubject () const
	{
		return Util::PlainTextString { ICH_->GetMUCSubject () };
	}

	bool ChannelCLEntry::CanChangeSubject () const
	{
		return !ICH_->GetChannelModes ().InviteMode_ ||
				ICH_->GetSelf ()->HighestRole () >= Operator;
	}

	void ChannelCLEntry::SetMUCSubject (const QString& subject)
	{
		ICH_->SetTopic (subject);
	}

	QList<ICLEntry*> ChannelCLEntry::GetParticipants ()
	{
		return ICH_->GetParticipants ();
	}

	bool ChannelCLEntry::IsAutojoined () const
	{
		return false;
	}

	// TODO implement this
	void ChannelCLEntry::Join ()
	{
		qWarning () << Q_FUNC_INFO << "implement me!";
	}

	void ChannelCLEntry::Leave (const QString& msg)
	{
		ICH_->Leave (msg);
	}

	QString ChannelCLEntry::GetNick () const
	{
		return ICH_->GetChannelsManager ()->GetOurNick ();
	}

	void ChannelCLEntry::SetNick (const QString& nick)
	{
		ICH_->SendPublicMessage ("/nick " + nick);
	}

	QString ChannelCLEntry::GetGroupName () const
	{
		return ICH_->GetChannelId ();
	}

	QVariantMap ChannelCLEntry::GetIdentifyingData () const
	{
		const auto& channelOpts = ICH_->GetChannelOptions ();
		const auto& serverOpts = ICH_->GetChannelsManager ()->GetServerOptions ();
		const auto& name = u"%1 on %2@%3:%4"_qsv
				.arg (GetNick (),
					  channelOpts.ChannelName_,
					  channelOpts.ServerName_)
				.arg (serverOpts.ServerPort_);
		return
		{
			{ Lits::HumanReadableName, name },
			{ Lits::Nickname, GetNick () },
			{ Lits::Channel, channelOpts.ChannelName_ },
			{ Lits::Server, channelOpts.ServerName_ },
			{ Lits::Port, serverOpts.ServerPort_ },
			{ Lits::Encoding, serverOpts.ServerEncoding_ },
			{ Lits::SSL, serverOpts.SSL_ },
		};
	}

	ChannelCLEntry::InviteCheckResult_t ChannelCLEntry::CanInvite (const ICLEntry&) const
	{
		return CannotInvite::UnsupportedFeature;
	}

	void ChannelCLEntry::InviteToMUC (ICLEntry&, const QString&)
	{
	}

	void ChannelCLEntry::HandleMessage (ChannelPublicMessage *msg)
	{
		AllMessages_ << msg;
		emit Emitter_.gotMessage (msg);
	}

	QByteArray ChannelCLEntry::GetAffName (const ICLEntry& participant) const
	{
		const auto& entry = dynamic_cast<const ChannelParticipantEntry&> (participant);
		return Aff2Str [entry.HighestRole ()];
	}

	MUCPerms_t ChannelCLEntry::GetPerms (const ICLEntry& participant) const
	{
		QList<QByteArray> roles;
		for (const auto& entry = dynamic_cast<const ChannelParticipantEntry&> (participant);
			 const auto& role : entry.Roles ())
			roles << Role2Str [role];

		MUCPerms_t result;
		if (!roles.isEmpty ())
			result ["permclass_role"] = std::move (roles);
		return result;
	}

	std::pair<QByteArray, QByteArray> ChannelCLEntry::GetKickPerm () const
	{
		return {};
	}

	std::pair<QByteArray, QByteArray> ChannelCLEntry::GetBanPerm () const
	{
		return {};
	}

	void ChannelCLEntry::SetPerm (ICLEntry& participant,
			const QByteArray& permClass,
			const QByteArray& perm,
			const QString& reason)
	{
		const auto& entry = dynamic_cast<const ChannelParticipantEntry&> (participant);

		if (permClass == "permclass_role")
			ICH_->SetRole (entry, Str2Role (Util::AsStringView (perm)), reason);
		else if (permClass == "permclass_managment")
			ICH_->ManageWithParticipant (entry, Str2Management (Util::AsStringView (perm)));
		else
			qWarning () << "unknown perm class" << permClass;
	}

	MUCPerms_t ChannelCLEntry::GetPossiblePerms () const
	{
		return Perms_;
	}

	Util::PlainTextString ChannelCLEntry::GetUserString (const QByteArray& id) const
	{
		static const QHash<QByteArray, QString> translations
		{
			{ "permclass_role", tr ("Role") },
			{ "participant", tr ("Participant") },
			{ "permclass_managment", tr ("Kick and Ban") },
			{ "kick", tr ("Kick") },
			{ "ban_by_name", tr ("Ban by nickname") },
			{ "ban_by_domain", tr ("Ban by mask (*!*@domain)") },
			{ "ban_by_user_and_domain", tr ("Ban by mask (*!user@domain)") },
			{ "kick_and_ban", tr ("Kick and ban") },
			{ "voiced", tr ("Voiced") },
			{ "halfoperator", tr ("HalfOperator") },
			{ "operator", tr ("Operator") },
			{ "admin", tr ("Admin") },
			{ "owner", tr ("Owner") },
		};
		return Util::PlainTextString { translations.value (id, QString::fromUtf8 (id)) };
	}

	bool ChannelCLEntry::IsLessByPerm (const ICLEntry& p1, const ICLEntry& p2) const
	{
		const auto& e1 = dynamic_cast<const ChannelParticipantEntry&> (p1);
		const auto& e2 = dynamic_cast<const ChannelParticipantEntry&> (p2);
		return e1.HighestRole () < e2.HighestRole ();
	}

	namespace
	{
		bool MayChange (ChannelRole ourRole,
				const ChannelParticipantEntry& entry,
				ChannelRole newRole)
		{
			const auto role = entry.HighestRole ();

			if (ourRole < ChannelRole::HalfOperator)
				return false;

			if (ourRole == ChannelRole::Owner)
				return true;

			if (role > ourRole)
				return false;

			if (newRole > ourRole)
				return false;

			return true;
		}

		bool MayManage (ChannelRole ourRole,
				const ChannelParticipantEntry& entry,
				const Util::PlainTextString& nick)
		{
			const auto role = entry.HighestRole ();

			if (ourRole < ChannelRole::HalfOperator)
				return false;

			if (ourRole == ChannelRole::Owner)
				return true;

			if (role > ourRole)
				return false;

			if (entry.GetEntryName () == nick)
				return false;

			return true;
		}
	}

	bool ChannelCLEntry::MayChangePerm (const ICLEntry& participant, const QByteArray& permClass, const QByteArray& perm) const
	{
		const auto& entry = dynamic_cast<const ChannelParticipantEntry&> (participant);
		const auto ourRole = ICH_->GetSelf ()->HighestRole ();

		if (permClass == "permclass_role")
			return MayChange (ourRole, entry, Str2Role (Util::AsStringView (perm)));
		if (permClass == "permclass_managment")
			return MayManage (ourRole, entry, ICH_->GetSelf ()->GetEntryName ());

		qWarning () << Q_FUNC_INFO
				<< "unknown perm class"
				<< permClass;
		return false;
	}

	bool ChannelCLEntry::IsMultiPerm (const QByteArray&) const
	{
		return true;
	}

	ChannelModes ChannelCLEntry::GetChannelModes () const
	{
		return ICH_->GetChannelModes ();
	}

	QWidget* ChannelCLEntry::GetConfigurationWidget ()
	{
		return new ChannelConfigWidget (this);
	}

	void ChannelCLEntry::AcceptConfiguration (QWidget *widget)
	{
		const auto cfg = qobject_cast<ChannelConfigWidget*> (widget);
		if (!cfg)
		{
			qWarning () << Q_FUNC_INFO
					<< "unable to cast"
					<< widget
					<< "to ChannelConfigWidget";
			return;
		}

		cfg->accept ();
	}

	void ChannelCLEntry::RequestBanList ()
	{
		ICH_->RequestBanList ();
	}

	void ChannelCLEntry::RequestExceptList ()
	{
		ICH_->RequestExceptList ();
	}

	void ChannelCLEntry::RequestInviteList ()
	{
		ICH_->RequestInviteList ();
	}

	void ChannelCLEntry::SetBanListItem (const QString& mask,
			const QString& nick, const QDateTime& date)
	{
		emit gotBanListItem (mask, nick, date);
	}

	void ChannelCLEntry::SetExceptListItem (const QString& mask,
			const QString& nick, const QDateTime& date)
	{
		emit gotExceptListItem (mask, nick, date);
	}

	void ChannelCLEntry::SetInviteListItem (const QString& mask,
			const QString& nick, const QDateTime& date)
	{
		emit gotInviteListItem (mask, nick, date);
	}

	void ChannelCLEntry::AddBanListItem (const QString& mask)
	{
		ICH_->AddBanListItem (mask);
	}

	void ChannelCLEntry::RemoveBanListItem (const QString& mask)
	{
		ICH_->RemoveBanListItem (mask);
	}

	void ChannelCLEntry::AddExceptListItem (const QString& mask)
	{
		ICH_->AddExceptListItem (mask);
	}

	void ChannelCLEntry::RemoveExceptListItem (const QString& mask)
	{
		ICH_->RemoveExceptListItem (mask);
	}

	void ChannelCLEntry::AddInviteListItem (const QString& mask)
	{
		ICH_->AddInviteListItem (mask);
	}

	void ChannelCLEntry::RemoveInviteListItem (const QString& mask)
	{
		ICH_->RemoveInviteListItem (mask);
	}

	void ChannelCLEntry::SetNewChannelModes (const ChannelModes& modes)
	{
		ICH_->SetNewChannelModes (modes);
	}

	QString ChannelCLEntry::Role2String (ChannelRole role) const
	{
		return QString::fromUtf8 (Role2Str [role]);
	}
}
