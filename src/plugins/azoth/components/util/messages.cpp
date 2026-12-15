/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "messages.h"
#include "interfaces/azoth/imucentry.h"
#include "hooksinstance.h"

namespace LC::Azoth
{
	bool IsHighlight (const IMessage& msg)
	{
		if (HooksInstance::Instance ().Emit (&Hooks::checkingHighlight, msg).IsAsserted ())
			return true;

		const auto mucEntry = qobject_cast<IMUCEntry*> (msg.ParentCLEntry ());
		return mucEntry && msg.GetBody ().contains (mucEntry->GetNick (), Qt::CaseInsensitive);
	}
}
