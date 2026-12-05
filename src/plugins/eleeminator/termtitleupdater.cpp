/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "termtitleupdater.h"
#include <optional>
#include <QFile>
#include <QTimer>
#include <qtermwidget.h>
#include "termtab.h"

namespace LC::Eleeminator
{
	namespace
	{
		std::optional<QString> GetForegroundCommand (QTermWidget& term)
		{
			const auto pid = term.getForegroundProcessId ();
			if (pid == term.getShellPID ())
				return {};

			QFile commFile { "/proc/" + QString::number (pid) + "/comm" };
			if (!commFile.open (QIODevice::ReadOnly))
				return {};

			return QString::fromUtf8 (commFile.readAll ().trimmed ());
		}
	}

	TitleUpdater::TitleUpdater (QTermWidget& term, TermTab& tab)
	: QObject { &tab }
	, Term_ { term }
	, Tab_ { tab }
	{
		Timer_.setTimerType (Qt::VeryCoarseTimer);
		Timer_.callOnTimeout (this, &TitleUpdater::UpdateTitle);
		Timer_.start (3000);

		QTimer::singleShot (0, this, &TitleUpdater::UpdateTitle);
	}

	void TitleUpdater::UpdateTitle ()
	{
		auto cwd = Term_.workingDirectory ();
		while (cwd.endsWith ('/'))
			cwd.chop (1);

		const auto& command = GetForegroundCommand (Term_);
		const auto& cmd = command ?
				*command :
				Tab_.GetTabClassInfo ().VisibleName_;
		const auto& title = cwd.isEmpty () ?
				cmd :
				(cwd.section ('/', -1, -1) + " : " + cmd);

		Tab_.SetTabName (title);
	}
}
