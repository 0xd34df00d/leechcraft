/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "ircserverclentry.h"
#include <QAction>
#include "ircaccount.h"
#include "ircmessage.h"
#include "ircserverhandler.h"
#include "clientconnection.h"
#include "ircparser.h"
#include "servercommandmessage.h"
#include "serverinfowidget.h"
#include "localtypes.h"

namespace LC::Azoth::Acetamide
{
	IrcServerCLEntry::IrcServerCLEntry (IrcServerHandler *handler,
			IrcAccount *account)
	: EntryBase { account }
	, ISH_ { handler }
	{
		const auto showChannels = new QAction { tr ("Channels list"), this };
		connect (showChannels,
				&QAction::triggered,
				this,
				[this] { ISH_->showChannels (); });
		Actions_ << showChannels;
	}

	IrcServerHandler* IrcServerCLEntry::GetIrcServerHandler () const
	{
		return ISH_;
	}

	IAccount* IrcServerCLEntry::GetParentAccount () const
	{
		return Account_;
	}

	ICLEntry::Features IrcServerCLEntry::GetEntryFeatures () const
	{
		return FSessionEntry;
	}

	ICLEntry::EntryType IrcServerCLEntry::GetEntryType () const
	{
		return EntryType::MUC;
	}

	std::optional<EntryPersistentId> IrcServerCLEntry::GetPersistentId () const
	{
		return EntryPersistentId::FromString (ISH_->GetServerId ());
	}

	EntryConventionalId IrcServerCLEntry::GetConventionalId () const
	{
		return EntryConventionalId::FromString (ISH_->GetServerId ());
	}

	Util::PlainTextString IrcServerCLEntry::GetEntryName () const
	{
		return Util::PlainTextString { ISH_->GetServerId () };
	}

	void IrcServerCLEntry::SetEntryName (const QString&)
	{
	}

	QStringList IrcServerCLEntry::Groups () const
	{
		return { tr ("Servers") };
	}

	void IrcServerCLEntry::SetGroups (const QStringList&)
	{
	}

	QStringList IrcServerCLEntry::Variants () const
	{
		return { "" };
	}

	void IrcServerCLEntry::SendMessage (const OutgoingMessage& message)
	{
		new ServerCommandMessage (message.Body_, this);
	}

	const ICLEntry& IrcServerCLEntry::AsCLEntry () const
	{
		return *this;
	}

	IMUCEntry::MUCFeatures IrcServerCLEntry::GetMUCFeatures () const
	{
		return {};
	}

	Util::PlainTextString IrcServerCLEntry::GetMUCSubject () const
	{
		return {};
	}

	bool IrcServerCLEntry::CanChangeSubject () const
	{
		return false;
	}

	void IrcServerCLEntry::SetMUCSubject (const QString&)
	{
	}

	QList<ICLEntry*> IrcServerCLEntry::GetParticipants ()
	{
		return {};
	}

	bool IrcServerCLEntry::IsAutojoined () const
	{
		return false;
	}

	void IrcServerCLEntry::Join ()
	{
		ISH_->GetParser ()->NickCommand ({ ISH_->GetNickName () });
	}

	void IrcServerCLEntry::Leave (const QString&)
	{
		ISH_->SendQuit ();
	}

	QString IrcServerCLEntry::GetNick () const
	{
		return ISH_->GetNickName ();
	}

	void IrcServerCLEntry::SetNick (const QString& nick)
	{
		ISH_->SetNickName (nick);
	}

	QString IrcServerCLEntry::GetGroupName () const
	{
		return {};
	}

	QString IrcServerCLEntry::GetRealId (const ICLEntry&) const
	{
		return {};
	}

	QVariantMap IrcServerCLEntry::GetIdentifyingData () const
	{
		const auto& name = QStringLiteral ("%1 on %2:%3")
				.arg (ISH_->GetNickName (),
						ISH_->GetServerOptions ().ServerName_)
				.arg (ISH_->GetServerOptions ().ServerPort_);
		return
		{
			{ Lits::HumanReadableName, name },
			{ Lits::Nickname, ISH_->GetNickName () },
			{ Lits::Server, ISH_->GetServerOptions ().ServerName_ },
			{ Lits::Port, ISH_->GetServerOptions ().ServerPort_ },
			{ Lits::Encoding, ISH_->GetServerOptions ().ServerEncoding_ },
			{ Lits::SSL, ISH_->GetServerOptions ().SSL_ },
		};
	}

	IrcServerCLEntry::InviteCheckResult_t IrcServerCLEntry::CanInvite (const ICLEntry&) const
	{
		return CannotInvite::UnsupportedFeature;
	}

	void IrcServerCLEntry::InviteToMUC (ICLEntry&, const QString&)
	{
	}

	QWidget* IrcServerCLEntry::GetConfigurationWidget ()
	{
		return new ServerInfoWidget (this);
	}

	void IrcServerCLEntry::AcceptConfiguration (QWidget*)
	{
		// there is nothing to implement
	}
}
