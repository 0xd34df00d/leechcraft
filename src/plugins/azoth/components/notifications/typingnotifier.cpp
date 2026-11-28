/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "typingnotifier.h"
#include "interfaces/azoth/iclentry.h"
#include "util/azoth/util.h"
#include "components/managers/entriesmanager.h"
#include "notificationsmanager.h"
#include "types.h"

namespace LC::Azoth::Notifications
{
	TypingNotifier::TypingNotifier (const EntriesManager& entriesMgr,
			NotificationsManager& notifications,
			QObject *parent)
	: QObject { parent }
	, Notifications_ { notifications }
	{
		entriesMgr.OnEachEntry (*this,
				[this] (ICLEntry& entry)
				{
					auto& emitter = entry.GetCLEntryEmitter ();
					connect (&emitter,
							&Emitters::CLEntry::chatPartStateChanged,
							this,
							std::bind_front (&TypingNotifier::HandleChatPartStateChanged, this, std::ref (entry)));

					connect (&emitter,
							&Emitters::CLEntry::statusChanged,
							this,
							[&] (const EntryStatus& status, const QString& variant)
							{
								if (!IsOnline (status.State_))
									HandleVariantStopped (entry, variant);
							});
				});
		connect (&entriesMgr,
				&EntriesManager::aboutToBeRemoved,
				this,
				[this] (const QList<ICLEntry*>& entries)
				{
					for (const auto entry : entries)
						if (const auto variants = TypingVariants_.take (entry->GetGlobalStrongestId ());
							!variants.isEmpty ())
							Notifications_.Cancel<Typing> (*entry);
				});
		connect (&entriesMgr,
				&EntriesManager::strongestIdChanged,
				this,
				[this] (const GlobalConventionalId& oldId, const GlobalConventionalId& newId)
				{
					if (const auto oldVars = TypingVariants_.take (oldId);
						!oldVars.isEmpty ())
						TypingVariants_ [newId] = oldVars;
					else
						TypingVariants_.remove (newId);
				});
	}

	namespace
	{
		enum class ContactTypingEdge : bool
		{
			NoChange,
			Changed,
		};

		ContactTypingEdge RemoveVariant (auto& hash, auto variants, const QString& variant)
		{
			if (variants == hash.end ())
				return ContactTypingEdge::NoChange;

			variants->remove (variant);
			if (variants->isEmpty ())
			{
				hash.erase (variants);
				return ContactTypingEdge::Changed;
			}

			return ContactTypingEdge::NoChange;
		}
	}

	void TypingNotifier::HandleVariantStopped (const ICLEntry& entry, const QString& variant)
	{
		if (const auto variants = TypingVariants_.find (entry.GetGlobalStrongestId ());
			RemoveVariant (TypingVariants_, variants, variant) == ContactTypingEdge::Changed)
			Notifications_.Cancel<Typing> (entry);
	}

	void TypingNotifier::HandleChatPartStateChanged (ICLEntry& entry, ChatPartState state, const QString& variant)
	{
		if (state != CPSComposing)
		{
			HandleVariantStopped (entry, variant);
			return;
		}

		const auto& id = entry.GetGlobalStrongestId ();
		if (const auto variants = TypingVariants_.find (id);
			variants == TypingVariants_.end ())
		{
			TypingVariants_.insert (id, { variant });
			Notifications_.Notify (entry, Typing {});
		}
		else
			variants->insert (variant);
	}
}
