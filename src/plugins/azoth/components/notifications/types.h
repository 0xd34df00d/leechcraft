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
#include <interfaces/azoth/iclentry.h>

namespace LC::Azoth::Notifications
{
	struct AuthRequest
	{
		Util::PlainTextString Message_;
	};

	struct TheirSubscription
	{
		Util::PlainTextString Message_;

		enum class Kind
		{
			Subscribed,
			Unsubscribed,
		} Kind_;
	};

	struct OurSubscription
	{
		Util::PlainTextString Message_;

		enum class Kind
		{
			Granted,
			Cancelled,
		} Kind_;
	};

	struct Typing {};
}
