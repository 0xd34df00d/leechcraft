/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

namespace LC::Util
{
	/** @brief A value that is ignored by comparisons.
	 *
	 * Any two objects of this type are equal, so a defaulted
	 * `operator==()` of a struct ignores its `Irrelevant` members.
	 */
	template<typename T>
	struct Irrelevant
	{
		T Value_ {};

		constexpr bool operator== (const Irrelevant&) const { return true; }
	};
}
