/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "ondiskstorage.h"
#include <QDir>
#include <QSqlError>
#include <util/db/oral/oral.h>
#include <util/sys/paths.h>
#include <util/azoth/entryidoral.h>
#include "entrystats.h"

namespace LC::Azoth::LastSeen
{
	struct OnDiskStorage::Record
	{
		Util::oral::PKey<GlobalStrongestId, Util::oral::NoAutogen> EntryId_;
		QDateTime Available_;
		QDateTime Online_;
		QDateTime StatusChange_;

		static Record FromEntryStats (const GlobalStrongestId& entryId, const EntryStats& stats)
		{
			return
			{
				.EntryId_ = entryId,
				.Available_ = stats.Available_,
				.Online_ = stats.Online_,
				.StatusChange_ = stats.StatusChange_
			};
		}

		constexpr static auto ClassName = "EntryStats2"_ct;
	};
}

using StatsRecord = LC::Azoth::LastSeen::OnDiskStorage::Record;

ORAL_ADAPT_STRUCT (StatsRecord,
		EntryId_,
		Available_,
		Online_,
		StatusChange_)

namespace LC::Azoth::LastSeen
{
	namespace sph = Util::oral::sph;

	OnDiskStorage::OnDiskStorage (QObject *parent)
	: QObject { parent }
	, DB_ { QSqlDatabase::addDatabase ("QSQLITE",
				Util::GenConnectionName ("org.LeechCraft.Azoth.LastSeen.EntryStats")) }
	{
		const auto& cacheDir = Util::GetUserDir (Util::UserDir::Cache, "azoth/lastseen");
		DB_.setDatabaseName (cacheDir.filePath ("entrystats.db"));

		if (!DB_.open ())
		{
			qWarning () << "cannot open the database";
			Util::DBLock::DumpError (DB_.lastError ());
			throw std::runtime_error { "Cannot create database" };
		}

		Util::RunTextQuery (DB_, "PRAGMA synchronous = NORMAL;");
		Util::RunTextQuery (DB_, "PRAGMA journal_mode = WAL;");

		AdaptedRecord_ = Util::oral::AdaptPtr<Record> (DB_);
	}

	OnDiskStorage::~OnDiskStorage () = default;

	std::optional<EntryStats> OnDiskStorage::GetEntryStats (const GlobalStrongestId& entryId)
	{
		const auto row = AdaptedRecord_->SelectOne (sph::fields<&Record::Available_, &Record::Online_, &Record::StatusChange_>,
				sph::f<&Record::EntryId_> == entryId);
		if (!row)
			return {};

		const auto& [available, online, statusChange] = *row;
		return EntryStats { .Available_ = available, .Online_ = online, .StatusChange_ = statusChange };
	}

	void OnDiskStorage::SetEntryStats (const GlobalStrongestId& entryId, const EntryStats& stats)
	{
		AdaptedRecord_->Insert (Record::FromEntryStats (entryId, stats), Util::oral::InsertAction::Replace::Whole);
	}

	void OnDiskStorage::DeleteEntryStats (const GlobalStrongestId& entryId)
	{
		AdaptedRecord_->DeleteBy (sph::f<&Record::EntryId_> == entryId);
	}

	void OnDiskStorage::MoveEntryStats (const GlobalConventionalId& oldId, const GlobalStrongestId& newId)
	{
		// TODO replace with a single `UPDATE` when Oral learns conflict resolution in updates
		const auto entryStats = GetEntryStats (oldId);
		if (!entryStats)
			return;

		Util::DBLock lock { DB_ };
		lock.Init ();
		DeleteEntryStats (oldId);
		SetEntryStats (newId, *entryStats);
		lock.Good ();
	}
}
