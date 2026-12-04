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
	namespace detail
	{
		template<typename>
		constexpr bool IsHookFlag = false;

		template<typename Tag>
		constexpr bool IsHookFlag<Hooks::Flag<Tag>&> = true;
	}

	template<typename... Args>
	concept FlagHook = detail::IsHookFlag<Args... [sizeof... (Args) - 1]>;

	class HooksInstance : public Hooks
	{
	protected:
		HooksInstance () = default;
	public:
		static HooksInstance& Instance ();

		template<typename... UArgs, typename... Args>
			requires FlagHook<UArgs...>
		[[nodiscard]] auto Emit (void (Hooks::*ptr) (UArgs...), Args&&... args)
		{
			using FlagType = std::decay_t<UArgs... [sizeof... (UArgs) - 1]>;
			FlagType flag;
			emit (this->*ptr) (std::forward<Args> (args)..., flag);
			return flag;
		}
	};
}
