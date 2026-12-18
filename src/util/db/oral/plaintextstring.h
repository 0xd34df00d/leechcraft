/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QString>
#include <util/sll/richtextstring.h>
#include "utilitytypes.h"

namespace LC::Util::oral
{
	template<>
	struct ConvertT<PlainTextString>
		: ConvertVia<
			PlainTextString,
			QString,
			&PlainTextString::Serialize,
			&PlainTextString::Deserialize
		> {};
}
