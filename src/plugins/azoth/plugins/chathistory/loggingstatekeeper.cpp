/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "loggingstatekeeper.h"
#include <QSettings>
#include <QCoreApplication>
#include <QStringList>
#include <QtDebug>
#include <util/sll/prelude.h>
#include <interfaces/azoth/iclentry.h>
#include <interfaces/azoth/core/ientriesmanager.h>
#include <util/azoth/entryidops.h>

namespace LC::Azoth::ChatHistory
{
	LoggingStateKeeper::LoggingStateKeeper (const IEntriesManager& entries, QObject *parent)
	: QObject { parent }
	{
		LoadDisabled ();

		connect (&entries.GetEmitter (),
				&Emitters::EntriesManager::strongestIdChanged,
				this,
				[this] (const GlobalConventionalId& oldId, const GlobalConventionalId& newId)
				{
					if (const auto pos = DisabledIds_.find (oldId);
						pos != DisabledIds_.end ())
					{
						DisabledIds_.erase (pos);
						DisabledIds_.insert (newId);
						SaveDisabled ();
					}
				});
	}

	bool LoggingStateKeeper::IsLoggingEnabled (ICLEntry *entry) const
	{
		return !DisabledIds_.contains (entry->GetGlobalStrongestId ());
	}

	void LoggingStateKeeper::SetLoggingEnabled (ICLEntry *entry, bool enable)
	{
		const auto& id = entry->GetGlobalStrongestId ();
		if (enable)
			DisabledIds_.remove (id);
		else
			DisabledIds_ << id;

		SaveDisabled ();
	}

	void LoggingStateKeeper::LoadDisabled ()
	{
		QSettings settings (QCoreApplication::organizationName (),
				QCoreApplication::applicationName () + "_Azoth_ChatHistory");
		settings.remove ("DisabledIDs");		// drop the legacy IDs, TODO remove this Feb 2027

		for (const auto& str : settings.value ("DisabledIDs2").toStringList ())
			if (const auto id = Deserialize<GlobalStrongestId> (str))
				DisabledIds_ << *id;
	}

	void LoggingStateKeeper::SaveDisabled ()
	{
		auto items = Util::MapAs<QList> (DisabledIds_, &SerializeString<GlobalStrongestId>);
		items.sort ();

		QSettings settings (QCoreApplication::organizationName (),
				QCoreApplication::applicationName () + "_Azoth_ChatHistory");
		settings.setValue ("DisabledIDs2", items);
	}
}
