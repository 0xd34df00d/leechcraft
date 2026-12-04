/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <interfaces/azoth/azothcommon.h>

namespace LC::Azoth
{
	class ICLEntry;

	class IEntriesManager;
}

namespace LC::Azoth::ChatHistory
{
	class LoggingStateKeeper : public QObject
	{
		QSet<GlobalStrongestId> DisabledIds_;
	public:
		explicit LoggingStateKeeper (const IEntriesManager&, QObject* = nullptr);

		bool IsLoggingEnabled (ICLEntry*) const;
		void SetLoggingEnabled (ICLEntry*, bool);
	private:
		void LoadDisabled ();
		void SaveDisabled ();
	};
}
