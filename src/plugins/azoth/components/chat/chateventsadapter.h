/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/sll/richtextstring.h>

namespace LC::Azoth
{
	struct ChatEvent;
	struct EntryStatus;
	class ICLEntry;

	class ChatEventsAdapter : public QObject
	{
		Q_OBJECT
	protected:
		using QObject::QObject;
	public:
		static ChatEventsAdapter* MakeFor (ICLEntry&, QObject* = nullptr);
	protected:
		void EmitStatusEventImpl (const Util::PlainTextString& displayName, const EntryStatus& status);
	signals:
		void gotEvent (const ChatEvent&);
	};
}
