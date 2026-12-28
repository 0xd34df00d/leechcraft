/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QHash>
#include "interfaces/azoth/azothcommon.h"

namespace LC::Azoth
{
	class EntriesManager;
}

namespace LC::Azoth::Notifications
{
	class EntryNotifier;

	class TypingNotifier : public QObject
	{
		EntryNotifier& Notifier_;

		QHash<GlobalStrongestId, QSet<QString>> TypingVariants_;
	public:
		explicit TypingNotifier (const EntriesManager&, EntryNotifier&, QObject* = nullptr);
	private:
		void HandleVariantStopped (const ICLEntry&, const QString&);
		void HandleChatPartStateChanged (ICLEntry&, ChatPartState, const QString&);
	};
}
