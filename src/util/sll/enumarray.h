/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <array>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace LC::Util
{
	template<typename Enum>
	concept IsEnum = std::is_enum_v<Enum>;

	template<IsEnum Enum, typename V, size_t Count>
	struct EnumArray
	{
		std::array<V, Count> Values_;

		constexpr decltype (auto) operator[] (this auto&& self, Enum e)
		{
			const auto idx = static_cast<size_t> (e);
			if (idx >= self.Values_.size ())
				throw std::out_of_range { "EnumArray index out of range" };
			return self.Values_ [idx];
		}
	};

	template<IsEnum Enum, typename V, size_t Count>
	constexpr auto MakeEnumArray (std::pair<Enum, V> (&&values) [Count])
	{
		// TODO C++26 reflection: make sure all enum values are handled

		EnumArray<Enum, V, Count> result;
		EnumArray<Enum, bool, Count> seen {};

		for (auto& [idx, value] : values)
		{
			if (std::exchange (seen [idx], true))
				throw std::invalid_argument { "duplicate key in MakeEnumArray" };

			result [idx] = std::move (value);
		}

		return result;
	}
}
