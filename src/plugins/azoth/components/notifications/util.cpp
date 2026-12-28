/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "util.h"
#include "xmlsettingsmanager.h"

namespace LC::Azoth::Notifications
{
	const Util::PlainTextString EventTitle = "Azoth"_pts;

	bool AreMessageBodiesAllowed ()
	{
		return XmlSettingsManager::Instance ().property ("ShowMsgInNotifications").toBool ();
	}
}
