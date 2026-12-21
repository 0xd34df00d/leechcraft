/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include "interfaces/azoth/azothcommon.h"

namespace LC::Azoth
{
	class IAccount;

	class AccountsManager;
	class EntriesManager;
	class MessagesManager;
	class NotificationsManager;

	struct IncomingMessageInfo;
}

namespace LC::Azoth::Notifications
{
	class EntryNotifier : public QObject
	{
		NotificationsManager& Notifications_;
		QHash<IAccount*, QDateTime> LastAccountStatusChange_;
	public:
		explicit EntryNotifier (const AccountsManager&, const EntriesManager&, const MessagesManager&, NotificationsManager&, QObject* = nullptr);
	private:
		void HandleMessage (const IMessage&, const IncomingMessageInfo&);
		void HandleStatus (ICLEntry& entry, const EntryStatus& status, const QString& variant);
	};
}
