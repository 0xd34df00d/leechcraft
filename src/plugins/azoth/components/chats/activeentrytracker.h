/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include "interfaces/azoth/azothcommon.h"

namespace LC::Azoth
{
	class ChatTabsManager;
	class EntriesManager;

	class ActiveEntryTracker : public QObject
	{
		Q_OBJECT

		QList<GlobalStrongestId> CurrentEntries_;
		std::optional<GlobalStrongestId> LastActiveEntry_;
	public:
		explicit ActiveEntryTracker (const ChatTabsManager&, const EntriesManager&, QObject* = nullptr);

		bool IsCurrent (const GlobalStrongestId&) const;

		std::optional<GlobalStrongestId> GetMostRelevantEntryId () const;
	private:
		template<typename F>
		void WithTopChangeCheck (F&&);
	signals:
		void mostRelevantEntryChanged ();
	};
}
