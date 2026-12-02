/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QObject>
#include <QSqlDatabase>
#include <util/db/oral/oralfwd.h>
#include <interfaces/azoth/azothcommon.h>

namespace LC::Azoth::LastSeen
{
	struct EntryStats;

	class OnDiskStorage : public QObject
	{
	public:
		struct Record;
	private:
		QSqlDatabase DB_;

		Util::oral::ObjectInfo_ptr<Record> AdaptedRecord_;
	public:
		OnDiskStorage (QObject* = nullptr);
		~OnDiskStorage ();

		std::optional<EntryStats> GetEntryStats (const GlobalStrongestId&);
		void SetEntryStats (const GlobalStrongestId&, const EntryStats&);
		void DeleteEntryStats (const GlobalStrongestId&);

		void MoveEntryStats (const GlobalConventionalId&, const GlobalStrongestId&);
	};
}
