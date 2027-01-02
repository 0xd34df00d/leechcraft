/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QByteArray>
#include <interfaces/core/icoreproxyfwd.h>
#include <util/sll/richtextstring.h>
#include <util/threads/coro/taskfwd.h>
#include "guiconfig.h"

class QWidget;

namespace LC::Util
{
	/** @brief The parameters of a password request.
	 *
	 * @ingroup GuiUtil
	 */
	struct PasswordParams
	{
		/** The parent of the dialog, if it comes to asking the user.
		 */
		QWidget *Parent_ = nullptr;

		/** The key uniquely identifying the password in the storage.
		 */
		QByteArray Key_;

		/** What the dialog asks.
		 */
		RichTextString Prompt_;

		/** Whether a stored password will do. Unset this when the stored
		 * one is known to be wrong.
		 */
		bool UseStored_ = true;
	};

	/** @brief Returns the password for a key, asking the user if none is stored.
	 *
	 * Awaiting the returned task yields the password that a storage plugin
	 * like SecMan has under the key. If there is none, or if `UseStored_`
	 * is unset, the user is asked for the password in a dialog, and what
	 * they enter is stored under the key:
	 * ```cpp
	 * const auto password = co_await Util::GetPassword ({
	 * 			.Key_ = GetPassKey (),
	 * 			.Prompt_ = Util::PlainTextString { tr ("Enter the password for %1:") }.Arg (Util::Name (login)),
	 * 		},
	 * 		proxy);
	 * if (!password)
	 * 	co_return;
	 * ```
	 *
	 * @param params What to get and how to ask for it.
	 * @param proxy The core proxy used to communicate with the storage
	 * plugins.
	 * @return The password, or nothing if the user enters none or cancels
	 * the dialog, or if the dialog is destroyed before that, as it is along
	 * with its parent.
	 *
	 * @sa SavePassword()
	 *
	 * @ingroup GuiUtil
	 */
	UTIL_GUI_API Task<std::optional<QString>> GetPassword (PasswordParams params, ICoreProxy_ptr proxy);
}
