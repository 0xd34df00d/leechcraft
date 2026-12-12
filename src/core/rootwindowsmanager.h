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
#include <interfaces/core/irootwindowsmanager.h>
#include "mainwindow.h"

class QIcon;
class QScreen;
class QWindow;

namespace LC
{
	class TabManager;
	class MWProxy;

	class RootWindowsManager : public QObject
							 , public IRootWindowsManager
	{
		Q_OBJECT
		Q_INTERFACES (IRootWindowsManager)

		struct WinData
		{
			MainWindow *Window_;
			MWProxy *Proxy_;
			TabManager *TM_;
		};
		QList<WinData> Windows_;

		bool IsShuttingDown_ = false;
		std::optional<int> CurrentWindow_;
	public:
		RootWindowsManager (QObject* = nullptr);

		void Initialize ();
		void Release ();

		MainWindow* MakeMainWindow ();
		TabManager* GetTabManager (MainWindow*) const;
		TabManager* GetTabManager (int) const;

		bool WindowCloseRequested (MainWindow*);

		int GetWindowsCount () const override;
		int GetPreferredWindowIndex () const override;
		int GetPreferredWindowIndex (const ITabWidget*) const;
		int GetPreferredWindowIndex (const QByteArray&) const override;
		int GetWindowForTab (ITabWidget*) const override;
		int GetWindowIndex (QMainWindow*) const override;

		IMWProxy* GetMWProxy (int) const override;
		MainWindow* GetMainWindow (int) const override;
		ICoreTabWidget* GetTabWidget (int) const override;

		void AddTab (const QString&, QWidget*, AddTabFlags) override;

		struct TabMoveParams
		{
			QWidget *Tab_;
			int ToWindowIndex_;
		};

		void MoveTab (const TabMoveParams&);
	private:
		void ConnectSignals (QWidget*);

		MainWindow* CreateWindow (QScreen *screen, bool primary);

		template<typename F>
		void PerformWithSender (F&&);

		void CloseWindowTabs (int index);

		void HandleFocusWindowChanged (QWindow*);
	public slots:
		void moveTabToNewWindow ();
		void moveTabToExistingWindow ();
	private slots:
		void remove ();
		void changeTabName (const QString&);
		void changeTabIcon (const QIcon&);
		void bringToFront ();
	signals:
		void hookTabAdding (LC::IHookProxy_ptr, QWidget*);
		void hookTabIsRemoving (LC::IHookProxy_ptr, int index, int windowId);
		void hookGetPreferredWindowIndex (LC::IHookProxy_ptr, const QWidget*) const;
		void hookGetPreferredWindowIndex (LC::IHookProxy_ptr, const QByteArray&) const;
		void hookGetPreferredWindowIndex (LC::IHookProxy_ptr) const;
	};
}
