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
#include <QTimer>

class QTermWidget;

namespace LC::Eleeminator
{
	class TermTab;

	class TitleUpdater : public QObject
	{
		QTermWidget& Term_;
		TermTab& Tab_;

		QTimer Timer_;

		struct ChildProcessInfo
		{
			int Pid_;
			QString Command_;
		};

		std::optional<ChildProcessInfo> CachedChild_;
	public:
		TitleUpdater (QTermWidget& term, TermTab& tab);

		void UpdateTitle ();
	private:
		void RefreshCachedChild ();
	};
}
