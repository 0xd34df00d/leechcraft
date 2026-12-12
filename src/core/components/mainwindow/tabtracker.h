/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <memory>
#include <QPointer>
#include <QWidget>
#include <util/sll/reentrantcallqueue.h>
#include <util/sll/trackingpointer.h>
#include "mainwindow.h"
#include "separatetabwidget.h"

namespace LC
{
	class TabTracker : public QObject
	{
		Q_OBJECT

		Util::TrackingPointer<MainWindow> Window_;
		Util::TrackingPointer<SeparateTabWidget> Tabs_;

		using TabsList_t = QList<QPointer<QWidget>>;
		std::shared_ptr<TabsList_t> CurrentTabs_ = std::make_shared<TabsList_t> ();

		inline static QPointer<QWidget> ActiveTab_ {};

		inline static Util::ReentrantCallQueue Changes_ {};
	public:
		explicit TabTracker (SeparateTabWidget&, MainWindow&);

		[[nodiscard]] static Util::DefaultScopeGuard HoldNotifications ();
	private:
		template<typename F, typename... Args>
		auto WithSelf (F f, Args... args);

		static void HandleCurrentChanged (const Util::TrackingPointer<TabTracker>& self, const std::shared_ptr<TabsList_t>& currentTabs,
				const QPointer<QWidget>& prevTab, const QPointer<QWidget>& tab);
		static void SetActiveTab (const QPointer<QWidget>& tab);
	signals:
		void currentChanged (QWidget *current, QWidget *previous);
	};
}
