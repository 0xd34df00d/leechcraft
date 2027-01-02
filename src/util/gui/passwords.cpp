/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "passwords.h"
#include <interfaces/core/icoreproxy.h>
#include <util/sll/qtutil.h>
#include <util/threads/coro/task.h>
#include <util/xpc/passutils.h>
#include "asyncdialogs.h"

namespace LC::Util
{
	Task<std::optional<QString>> GetPassword (PasswordParams params, ICoreProxy_ptr proxy)
	{
		if (params.UseStored_)
			if (const auto stored = GetStoredPassword (params.Key_, proxy))
				co_return stored;

		const auto typed = co_await Dialogs::GetText ({
					.Parent_ = params.Parent_,
					.Title_ = "LeechCraft"_qs,
					.Label_ = params.Prompt_,
					.Echo_ = QLineEdit::Password,
				});
		if (!typed || typed->isEmpty ())
			co_return {};

		SavePassword (*typed, params.Key_, proxy);
		co_return typed;
	}
}
