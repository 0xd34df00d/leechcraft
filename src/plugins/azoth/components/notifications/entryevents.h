/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include "interfaces/azoth/azothcommon.h"
#include "typingtracker.h"

namespace LC::Azoth
{
	class IAccount;

	class AccountsManager;
	class EntriesManager;
	class MessagesManager;

	struct IncomingMessageInfo;
}

namespace LC::Azoth::Notifications
{
	class EntryNotifier;

	class EntryEvents : public QObject
	{
		EntryNotifier& Notifier_;
		QHash<IAccount*, QDateTime> LastAccountStatusChange_;

		TypingTracker TypingTracker_;
	public:
		explicit EntryEvents (const AccountsManager&, const EntriesManager&, const MessagesManager&, EntryNotifier&, QObject* = nullptr);
	private:
		void HandleMessage (const IMessage&, const IncomingMessageInfo&);
		void HandleStatus (ICLEntry& entry, const EntryStatus& status, const QString& variant);
	};
}
