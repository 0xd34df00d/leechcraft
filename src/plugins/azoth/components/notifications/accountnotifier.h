/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>

namespace LC::Azoth
{
	class AccountsManager;
}

namespace LC::Azoth::Notifications
{
	class AccountNotifier : public QObject
	{
	public:
		explicit AccountNotifier (const AccountsManager&, QObject *parent = nullptr);
	};
}
