/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/compat/functional.h>
#include "interfaces/azoth/core/ientriesmanager.h"
#include "interfaces/azoth/azothcommon.h"

namespace LC::Azoth
{
	class IAccount;
	class ICLEntry;

	class AccountsManager;

	class EntriesManager
		: public QObject
		, public IEntriesManager
	{
		Q_OBJECT

		QHash<GlobalStrongestId, ICLEntry*> Id2Entry_;

		QHash<GlobalStrongestId, quint64> SessionStableIds_;
		constexpr static quint64 StableSentinel = quint64 {};
		quint64 StableCounter_ = StableSentinel + 1;
	public:
		explicit EntriesManager (const AccountsManager&, QObject* = nullptr);

		void OnEachEntry (const QObject& context, std::copyable_function<void (ICLEntry&)> action) const;

		template<typename T = ICLEntry>
		T& GetEntry (const GlobalStrongestId&) const;

		template<typename T = ICLEntry>
		T* GetEntryOrNull (const GlobalStrongestId&) const;

		template<typename T = ICLEntry>
		T* GetEntryOrNull (const std::optional<GlobalStrongestId>& id) const
		{
			return id ? GetEntryOrNull<T> (*id) : nullptr;
		}

		std::optional<quint64> GetSessionStableId (const GlobalStrongestId&) const override;
		using IEntriesManager::GetSessionStableId;
	private:
		void AddAccount (IAccount&);

		void AddCLEntries (const QList<ICLEntry*>&, IAccount&);
		void RemoveCLEntries (const QList<ICLEntry*>&, IAccount&);
	signals:
		void added (const QList<ICLEntry*>&, IAccount&);
		void aboutToBeRemoved (const QList<ICLEntry*>&, IAccount&);
		void removed (const QList<ICLEntry*>&, IAccount&);

		void strongestIdChanged (const GlobalConventionalId& oldId, const GlobalConventionalId& newId, const ICLEntry& entry);
		void stableIdShadowed (quint64);
	};
}
