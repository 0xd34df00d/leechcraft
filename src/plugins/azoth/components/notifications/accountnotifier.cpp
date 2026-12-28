/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "accountnotifier.h"
#include "interfaces/azoth/iaccount.h"
#include "components/managers/accountsmanager.h"

namespace LC::Azoth::Notifications
{
	AccountNotifier::AccountNotifier (const AccountsManager& accounts, QObject *parent)
	: QObject { parent }
	{
		accounts.OnEachAccount (*this,
				[this] (IAccount& acc)
				{
					auto& emitter = acc.GetAccountEmitter ();
				});
	}
}
