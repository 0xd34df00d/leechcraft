/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include "../azothutilconfig.h"

namespace LC::Azoth
{
	class IAccount;
}

namespace LC::Azoth::Emitters
{
	class AZOTH_UTIL_API Protocol final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;
	signals:
		/** @brief Notifies about new account.
		 *
		 * @param[out] account The newly added account.
		 */
		void accountAdded (IAccount& account);

		/** @brief Notifies about an account having been removed.
		 *
		 * This signal should be emitted whenever an already registered
		 * account is removed, for example, as the result of the call to
		 * RemoveAccount().
		 *
		 * @param[out] account The just removed account.
		 */
		void accountRemoved (IAccount& account);
	};
}
