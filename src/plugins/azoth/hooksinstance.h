/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <concepts>
#include <util/azoth/hooks.h>

namespace LC::Azoth
{
	template<typename... Args>
	concept CancellableHook = std::same_as<Args... [sizeof... (Args) - 1], Hooks::CancellationFlag&>;

	class HooksInstance : public Hooks
	{
	protected:
		HooksInstance () = default;
	public:
		static HooksInstance& Instance ();

		template<typename... UArgs, typename... Args>
			requires CancellableHook<UArgs...>
		[[nodiscard]] CancellationFlag Emit (void (Hooks::*ptr) (UArgs...), Args&&... args)
		{
			CancellationFlag flag;
			emit (this->*ptr) (std::forward<Args> (args)..., flag);
			return flag;
		}
	};
}
