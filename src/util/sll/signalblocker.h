/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/compat/functional.h>

namespace LC::Util
{
	namespace detail
	{
		template<typename F>
		concept Slot = std::is_member_function_pointer_v<F> || std::is_function_v<F>;
	}

	class [[nodiscard]] SignalBlocker
	{
		const std::move_only_function<void () const> Reconnect_;
		const bool IsEngaged_;
	public:
		SignalBlocker (const SignalBlocker&) = delete;
		SignalBlocker (SignalBlocker&&) = delete;
		SignalBlocker& operator= (const SignalBlocker&) = delete;
		SignalBlocker& operator= (SignalBlocker&&) = delete;

		explicit SignalBlocker (auto sender,
				auto signal,
				auto receiver,
				detail::Slot auto slot,
				Qt::ConnectionType connType = Qt::AutoConnection)
		: Reconnect_ { [=] { QObject::connect (sender, signal, receiver, slot, connType); } }
		, IsEngaged_ { QObject::disconnect (sender, signal, receiver, slot) }
		{
		}

		~SignalBlocker ()
		{
			if (IsEngaged_)
				Reconnect_ ();
		}
	};
}
