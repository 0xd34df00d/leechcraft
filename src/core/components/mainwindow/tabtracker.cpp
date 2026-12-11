/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "tabtracker.h"
#include <util/sll/exceptions.h>
#include <util/sll/lambdaeventfilter.h>
#include <util/sll/logging.h>
#include <interfaces/ihavetabs.h>

namespace LC
{
	template<typename F, typename... Args>
	auto TabTracker::WithSelf (F f, Args... args)
	{
		return [=, self = Util::TrackingPointer { this }] { return f (self, args...); };
	}

	TabTracker::TabTracker (SeparateTabWidget& tabs, MainWindow& window)
	: Window_ { &window }
	, Tabs_ { &tabs }
	{
		connect (&tabs,
				&SeparateTabWidget::currentChangeObservedImmediately,
				this,
				[this] (const QPointer<QWidget>& tab, const QPointer<QWidget>& prevTab)
				{
					Changes_.Execute (WithSelf (&TabTracker::HandleCurrentChanged, CurrentTabs_, prevTab, tab));
				});
	}

	namespace
	{
		void Notify (const QPointer<QWidget>& tab, void (ITabWidget::*callback) (),
				std::source_location loc = std::source_location::current ())
		{
			const auto itw = qobject_cast<ITabWidget*> (tab);
			if (!itw)
				return;

			try
			{
				(itw->*callback) ();
			}
			catch (...)
			{
				Util::LogAt (loc).warning () << "tab callback failed for" << tab << Util::DescribeCurrentException ();
			}
		}
	}

	void TabTracker::HandleCurrentChanged (const Util::TrackingPointer<TabTracker>& self,
			const std::shared_ptr<TabsList_t>& currentTabs,
			const QPointer<QWidget>& prevTab, const QPointer<QWidget>& tab)
	{
		if (currentTabs->removeOne (prevTab))
			Notify (prevTab, &ITabWidget::TabLostCurrent);

		*currentTabs << tab;
		Notify (tab, &ITabWidget::TabMadeCurrent);

		if (self)
			emit self->currentChanged (tab, prevTab);
	}
}
