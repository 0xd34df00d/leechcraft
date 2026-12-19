/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QCoreApplication>
#include "entrybase.h"

namespace LC::Azoth::Acetamide
{
	class IrcAccount;

	class IrcParticipantEntry : public EntryBase
	{
		Q_DECLARE_TR_FUNCTIONS (LC::Azoth::Acetamide::IrcParticipantEntry)
	protected:
		QString Nick_;
		QString UserName_;
		QString HostName_;
		QString RealName_;
		QString ServerId_;
		bool IsPrivateChat_ = false;
	public:
		explicit IrcParticipantEntry (QString, IrcAccount* = nullptr);

		IAccount* GetParentAccount () const override;

		Features GetEntryFeatures () const override;
		EntryType GetEntryType () const override;

		Util::PlainTextString GetEntryName () const override;
		void SetEntryName (const QString&) override;

		QStringList Variants () const override;

		QString GetUserName () const;
		void SetUserName (const QString& user);

		QString GetHostName () const;
		void SetHostName (const QString& host);

		QString GetRealName () const;
		void SetRealName (const QString& realName);

		QString GetServerId () const;

		bool IsPrivateChat () const;
		void SetPrivateChat (bool isPrivate);
	};
}
