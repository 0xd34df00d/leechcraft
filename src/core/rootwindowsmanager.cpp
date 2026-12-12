/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "rootwindowsmanager.h"
#include <iterator>
#include <algorithm>
#include <utility>
#include <QGuiApplication>
#include <util/xpc/defaulthookproxy.h>
#include <interfaces/ihavetabs.h>
#include "core.h"
#include "mainwindow.h"
#include "mwproxy.h"
#include "tabmanager.h"
#include "dockmanager.h"
#include "xmlsettingsmanager.h"
#include "application.h"

#if defined (Q_OS_UNIX) && defined (HAVE_X11)
#include <X11/Xutil.h>

#include <util/x11/xwrapper.h>
#endif

namespace LC
{
	RootWindowsManager::RootWindowsManager (QObject *parent)
	: QObject (parent)
	{
		connect (qGuiApp,
				&QGuiApplication::focusWindowChanged,
				this,
				&RootWindowsManager::HandleFocusWindowChanged);
	}

	void RootWindowsManager::Initialize ()
	{
		const bool deskMode = Application::instance ()->arguments ().contains ("--desktop");
		if (!deskMode)
		{
			CreateWindow (QGuiApplication::primaryScreen (), true);
			return;
		}

		for (const auto screen : QGuiApplication::screens ())
			CreateWindow (screen, true);
	}

	void RootWindowsManager::Release ()
	{
		for (const auto& winData : Windows_)
		{
			const auto win = winData.Window_;
			CloseWindowTabs (GetWindowIndex (win));
			win->handleQuit ();
		}

		IsShuttingDown_ = true;
	}

	MainWindow* RootWindowsManager::MakeMainWindow ()
	{
		const auto win = CreateWindow (QGuiApplication::primaryScreen (), false);
		win->show ();
		return win;
	}

	TabManager* RootWindowsManager::GetTabManager (MainWindow *win) const
	{
		return GetTabManager (GetWindowIndex (win));
	}

	TabManager* RootWindowsManager::GetTabManager (int index) const
	{
		return Windows_.value (index).TM_;
	}

	bool RootWindowsManager::WindowCloseRequested (MainWindow *win)
	{
		if (Windows_ [0].Window_ == win)
			return false;

		const int index = GetWindowIndex (win);
		CloseWindowTabs (index);

		auto mainWindow = Windows_ [0].Window_;

		auto dm = Core::Instance ().GetDockManager ();
		for (const auto& dock : dm->GetWindowDocks (win))
			dm->MoveDock (dock, win, mainWindow);

		emit Emitter_.windowRemoved (index);

		Windows_.removeAt (index);
		if (CurrentWindow_ == index)
			CurrentWindow_.reset ();
		else if (CurrentWindow_ > index)
			--*CurrentWindow_;

		win->deleteLater ();

		return true;
	}

	int RootWindowsManager::GetWindowsCount () const
	{
		return Windows_.size ();
	}

	int RootWindowsManager::GetPreferredWindowIndex () const
	{
		const auto& hookProxy = std::make_shared<Util::DefaultHookProxy> ();
		emit hookGetPreferredWindowIndex (hookProxy);
		if (hookProxy->IsCancelled ())
			return hookProxy->GetReturnValue ().toInt ();

		const auto active = QApplication::activeWindow ();
		if (!active)
			return 0;

		for (int i = 0; i < GetWindowsCount (); ++i)
			if (Windows_ [i].Window_ == active)
				return i;

		return 0;
	}

	int RootWindowsManager::GetPreferredWindowIndex (const ITabWidget *itw) const
	{
		const auto widget = dynamic_cast<const QWidget*> (itw);

		const auto& hookProxy = std::make_shared<Util::DefaultHookProxy> ();
		emit hookGetPreferredWindowIndex (hookProxy, widget);
		if (hookProxy->IsCancelled ())
			return hookProxy->GetReturnValue ().toInt ();

		return GetPreferredWindowIndex (itw->GetTabClassInfo ().TabClass_);
	}

	int RootWindowsManager::GetPreferredWindowIndex (const QByteArray& tc) const
	{
		const auto& hookProxy = std::make_shared<Util::DefaultHookProxy> ();
		emit hookGetPreferredWindowIndex (hookProxy, tc);
		if (hookProxy->IsCancelled ())
			return hookProxy->GetReturnValue ().toInt ();

		const auto& winMode = XmlSettingsManager::Instance ()->
				property ("WindowSelectionMode").toString ();
		if (winMode == "current")
			return GetPreferredWindowIndex ();

		std::pair<int, int> currentMax { -1, 0 };
		for (int i = 0; i < GetWindowsCount (); ++i)
		{
			const auto tm = Windows_ [i].TM_;

			int count = 0;
			const auto widgetCount = tm->GetWidgetCount ();
			if (!widgetCount)
				return i;

			for (int j = 0; j < widgetCount; ++j)
			{
				auto other = qobject_cast<ITabWidget*> (tm->GetWidget (j));
				if (other->GetTabClassInfo ().TabClass_ == tc)
					++count;
			}

			if (count > currentMax.second)
				currentMax = { i, count };
		}

		return currentMax.first;
	}

	int RootWindowsManager::GetWindowForTab (ITabWidget *tab) const
	{
		auto tabWidget = dynamic_cast<QWidget*> (tab);
		for (int i = 0; i < GetWindowsCount (); ++i)
		{
			const auto tw = Windows_ [i].Window_->GetTabWidget ();
			if (tw->IndexOf (tabWidget) >= 0)
				return i;
		}

		return -1;
	}

	int RootWindowsManager::GetWindowIndex (QMainWindow *w) const
	{
		const auto pos = std::ranges::find (Windows_, w, &WinData::Window_);
		return pos == Windows_.end () ? -1 : std::distance (Windows_.begin (), pos);
	}

	MainWindow* RootWindowsManager::GetMainWindow (int index) const
	{
		return Windows_.value (index).Window_;
	}

	IMWProxy* RootWindowsManager::GetMWProxy (int index) const
	{
		return Windows_ [index].Proxy_;
	}

	ICoreTabWidget* RootWindowsManager::GetTabWidget (int index) const
	{
		const auto window = GetMainWindow (index);
		return window ? window->GetTabWidget () : nullptr;
	}

	MainWindow* RootWindowsManager::CreateWindow (QScreen *screen, bool primary)
	{
		const auto nextIdx = Windows_.size ();

		const auto win = new MainWindow (screen, primary, nextIdx);
		const auto tm = new TabManager (win->GetTabWidget (), win, win->GetTabWidget ());
		const auto docks = Core::Instance ().GetDockManager ();

		connect (tm,
				&TabManager::currentTabChanged,
				docks,
				[=] (QWidget *tab) { docks->HandleTabChanged (tab, *win); });

		Windows_.push_back ({ win, new MWProxy (win), tm });
		win->Init ();

		emit Emitter_.windowAdded (nextIdx);

		return win;
	}

	template<typename F>
	void RootWindowsManager::PerformWithSender (F&& f)
	{
		if (IsShuttingDown_)
			return;

		const auto w = qobject_cast<QWidget*> (sender ());

		const int idx = GetWindowForTab (qobject_cast<ITabWidget*> (w));
		if (idx < 0)
		{
			qWarning () << Q_FUNC_INFO
					<< "no window for tab"
					<< w;
			return;
		}

		f (Windows_ [idx].TM_, w, idx);
	}

	void RootWindowsManager::MoveTab (const TabMoveParams& params)
	{
		const auto widget = params.Tab_;
		const auto fromWin = GetWindowForTab (qobject_cast<ITabWidget*> (widget));
		if (fromWin < 0)
		{
			qWarning () << Q_FUNC_INFO
					<< "no window for tab"
					<< widget;
			return;
		}

		const auto sourceTW = Windows_ [fromWin].Window_->GetTabWidget ();
		const auto tabIdx = sourceTW->IndexOf (widget);
		const auto& name = sourceTW->TabText (tabIdx);
		const auto& icon = sourceTW->TabIcon (tabIdx);

		const Util::Emitters::RootWindowsManager::TabMove move
		{
			.FromWindowIndex_ = fromWin,
			.ToWindowIndex_ = params.ToWindowIndex_,
			.Tab_ = widget,
		};
		emit Emitter_.tabIsMoving (move);

		auto targetMgr = Windows_ [params.ToWindowIndex_].TM_;
		Windows_ [fromWin].TM_->remove (widget);
		targetMgr->add (name, widget);
		targetMgr->changeTabIcon (widget, icon);

		emit Emitter_.tabMoved (move);
	}

	void RootWindowsManager::CloseWindowTabs (int index)
	{
		const auto& data = Windows_ [index];
		for (int i = data.TM_->GetWidgetCount () - 1; i >= 0; --i)
			qobject_cast<ITabWidget*> (data.TM_->GetWidget (i))->Remove ();
	}

	void RootWindowsManager::HandleFocusWindowChanged (QWindow *window)
	{
		if (!window || IsShuttingDown_)
			return;

		const auto pos = std::ranges::find_if (Windows_,
				[window] (const WinData& data) { return data.Window_->windowHandle () == window; });
		if (pos == Windows_.end ())
			return;

		const int index = std::distance (Windows_.begin (), pos);
		if (index == CurrentWindow_)
			return;

		const Util::Emitters::RootWindowsManager::CurrentWindowChange change
		{
			.FromWindowIndex_ = std::exchange (CurrentWindow_, index),
			.ToWindowIndex_ = index,
		};
		emit Emitter_.currentWindowChanged (change);
	}

	void RootWindowsManager::moveTabToNewWindow ()
	{
		MakeMainWindow ();

		const auto fromWin = sender ()->property ("FromWindowIndex").toInt ();
		MoveTab ({
				.Tab_ = Windows_ [fromWin].TM_->GetWidget (sender ()->property ("TabIndex").toInt ()),
				.ToWindowIndex_ = GetWindowsCount () - 1,
			});
	}

	void RootWindowsManager::moveTabToExistingWindow ()
	{
		const auto fromWin = sender ()->property ("FromWindowIndex").toInt ();
		MoveTab ({
				.Tab_ = Windows_ [fromWin].TM_->GetWidget (sender ()->property ("TabIndex").toInt ()),
				.ToWindowIndex_ = sender ()->property ("ToWindowIndex").toInt (),
			});
	}

	namespace
	{
#if defined (Q_OS_UNIX) && defined (HAVE_X11)
		void SetWMClass (QWidget *w, QByteArray name)
		{
			const auto xwrapper = Util::XWrapper::Instance ();
			if (!xwrapper)
				return;

			XClassHint hint;
			hint.res_class = name.data ();
			hint.res_name = strdup ("leechcraft");
			XSetClassHint (xwrapper->GetDisplay (), w->winId (), &hint);
			free (hint.res_name);
		}
#else
		void SetWMClass (QWidget*, QByteArray)
		{
		}
#endif
	}

	void RootWindowsManager::AddTab (const QString& name, QWidget *w, AddTabFlags flags)
	{
		auto raiseIfNeeded = [=, this] (int idx)
		{
			if (!(flags & AddTabFlag::Background))
				Windows_ [idx].TM_->bringToFront (w);
		};

		auto itw = qobject_cast<ITabWidget*> (w);

		if (const auto idx = GetWindowForTab (itw);
			idx != -1)
		{
			raiseIfNeeded (idx);
			return;
		}

		const auto& hookProxy = std::make_shared<Util::DefaultHookProxy> ();
		emit hookTabAdding (hookProxy, w);
		if (hookProxy->IsCancelled ())
			return;

		int winIdx = GetPreferredWindowIndex (itw);

		if (winIdx == -1)
		{
			MakeMainWindow ();
			winIdx = Windows_.size () - 1;
		}

		while (winIdx >= Windows_.size ())
			MakeMainWindow ();

		auto& window = Windows_ [winIdx];

		const auto& tc = itw->GetTabClassInfo ().TabClass_;
		window.Window_->setWindowRole (QString::fromUtf8 (tc));
		SetWMClass (window.Window_, tc);
		window.TM_->add (name, w);
		emit Emitter_.tabAdded (winIdx, w);

		ConnectSignals (w);

		raiseIfNeeded (winIdx);
	}

	void RootWindowsManager::ConnectSignals (QWidget *w)
	{
		connect (w,
				SIGNAL (removeTab ()),
				this,
				SLOT (remove ()));

		const auto mo = w->metaObject ();
		const auto hasSignal = [mo] (const char *signal)
		{
			return mo->indexOfSignal (QMetaObject::normalizedSignature (signal).constData ()) >= 0;
		};
		if (hasSignal ("changeTabName (QString)"))
			connect (w,
					SIGNAL (changeTabName (QString)),
					this,
					SLOT (changeTabName (QString)));
		if (hasSignal ("changeTabIcon (QIcon)"))
			connect (w,
					SIGNAL (changeTabIcon (QIcon)),
					this,
					SLOT (changeTabIcon (QIcon)));
		if (hasSignal ("raiseTab ()"))
			connect (w,
					SIGNAL (raiseTab ()),
					this,
					SLOT (bringToFront ()));
	}

	void RootWindowsManager::remove ()
	{
		PerformWithSender ([this] (TabManager *tm, QWidget *w, int winIdx)
			{
				const auto& hookProxy = std::make_shared<Util::DefaultHookProxy> ();
				emit hookTabIsRemoving (hookProxy, tm->FindTabForWidget (w), winIdx);
				if (hookProxy->IsCancelled ())
					return;

				emit Emitter_.tabIsRemoving (winIdx, w);
				tm->remove (w);
			});
	}

	void RootWindowsManager::changeTabName (const QString& name)
	{
		PerformWithSender ([&name] (TabManager *tm, QWidget *w, int) { tm->changeTabName (w, name); });
	}

	void RootWindowsManager::changeTabIcon (const QIcon& icon)
	{
		PerformWithSender ([&icon] (TabManager *tm, QWidget *w, int) { tm->changeTabIcon (w, icon); });
	}

	void RootWindowsManager::bringToFront ()
	{
		PerformWithSender ([] (TabManager *tm, QWidget *w, int) { tm->bringToFront (w); });
	}
}
