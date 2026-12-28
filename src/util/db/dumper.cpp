/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "dumper.h"

#include <QCoreApplication>
#include <QProcess>
#include <QtDebug>
#include <util/sll/qtutil.h>
#include <util/sll/visitor.h>
#include <util/threads/coro.h>

namespace LC::Util
{
	namespace
	{
		struct Tr
		{
			Q_DECLARE_TR_FUNCTIONS (LC::Util::DumpSqlite)
		};

		Either<PlainTextString, Void> CheckProcessFinishStatus (const ProcessOutcome& outcome, QProcess& process)
		{
			if (outcome == ProcessOutcome { ProcessExited { .Code_ = 0 } })
				return Void {};

			const auto& procStdErr = process.readAllStandardError ();
			const auto& message = Visit (outcome,
					[] (const ProcessFailedToStart& failed)
					{
						return Tr::tr ("Unable to start dumping process: %1. Do you have sqlite3 installed?")
								.arg (failed.Error_);
					},
					[&] (ProcessCrashed)
					{
						const auto& procErr = process.errorString ();
						return procStdErr.isEmpty () ?
								Tr::tr ("Dumping process crashed: %1.").arg (procErr) :
								Tr::tr ("Dumping process crashed: %1 (%2).").arg (procErr, procStdErr);
					},
					[&] (ProcessExited exited)
					{
						return Tr::tr ("Dumping process returned an error: %1 (%2).")
								.arg (exited.Code_)
								.arg (procStdErr);
					});
			return Left { PlainTextString { message } };
		}
	}

	Task<Either<PlainTextString, Void>> DumpSqlite (QString from, QString to)
	{
		QProcess dumper;
		QProcess restorer;

		dumper.setStandardOutputProcess (&restorer);

		static const auto sqlite = "sqlite3"_qs;
		dumper.start (sqlite, { from, ".dump"_qs });
		restorer.start (sqlite, { to });

		const auto dumperOutcome = co_await dumper;
		co_await CheckProcessFinishStatus (dumperOutcome, dumper);

		const auto restorerOutcome = co_await restorer;
		co_await CheckProcessFinishStatus (restorerOutcome, restorer);

		co_return Void {};
	}
}
