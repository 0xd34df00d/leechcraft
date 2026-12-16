/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "activeentrytracker.h"
#include "components/managers/entriesmanager.h"
#include "chattabsmanager.h"

namespace LC::Azoth
{
	ActiveEntryTracker::ActiveEntryTracker (const ChatTabsManager& tabs, const EntriesManager& entries, QObject *parent)
	: QObject { parent }
	{
		connect (&tabs,
				&ChatTabsManager::entryMadeActive,
				this,
				[this] (const GlobalStrongestId& id)
				{
					WithTopChangeCheck ([&] { LastActiveEntry_ = id; });
				});
		connect (&tabs,
				&ChatTabsManager::entryMadeCurrent,
				this,
				[this] (const GlobalStrongestId& id)
				{
					WithTopChangeCheck ([&]
							{
								CurrentEntries_.removeOne (id);
								CurrentEntries_.append (id);
							});
				});

		connect (&tabs,
				&ChatTabsManager::entryLostCurrent,
				this,
				[this] (const GlobalStrongestId& id)
				{
					WithTopChangeCheck ([&]
							{
								if (LastActiveEntry_ == id)
									LastActiveEntry_.reset ();
								CurrentEntries_.removeOne (id);
							});
				});

		connect (&entries,
				&EntriesManager::added,
				this,
				[this] (const QList<ICLEntry*>& added)
				{
					if (const auto top = GetMostRelevantEntryId ();
						top && std::ranges::contains (added, *top, &ICLEntry::GetGlobalStrongestId))
						emit mostRelevantEntryChanged ();
				});
		connect (&tabs,
				&ChatTabsManager::tabsIdsAboutToChange,
				this,
				[this] (const GlobalStrongestId& from, const GlobalStrongestId& to)
				{
					const auto updatedStaleTab = GetMostRelevantEntryId () == to;

					WithTopChangeCheck ([&]
							{
								if (LastActiveEntry_ == from)
									LastActiveEntry_ = to;

								const auto fromPos = std::ranges::find (CurrentEntries_, from);
								const auto toPos = std::ranges::find (CurrentEntries_, to);
								if (fromPos == CurrentEntries_.end ())
									return;

								if (toPos != CurrentEntries_.end ())
								{
									*std::max (fromPos, toPos) = to;
									CurrentEntries_.erase (std::min (fromPos, toPos));
								}
								else
									*fromPos = to;
							});

					if (updatedStaleTab)
						emit mostRelevantEntryChanged ();
				});
	}

	bool ActiveEntryTracker::IsCurrent (const GlobalStrongestId& id) const
	{
		return LastActiveEntry_ == id || CurrentEntries_.contains (id);
	}

	std::optional<GlobalStrongestId> ActiveEntryTracker::GetMostRelevantEntryId () const
	{
		if (LastActiveEntry_)
			return LastActiveEntry_;
		return CurrentEntries_.isEmpty () ? std::nullopt : std::optional { CurrentEntries_.back () };
	}

	template<typename F>
	void ActiveEntryTracker::WithTopChangeCheck (F&& f)
	{
		const auto prevTop = GetMostRelevantEntryId ();
		std::forward<F> (f) ();
		if (prevTop != GetMostRelevantEntryId ())
			emit mostRelevantEntryChanged ();
	}
}
