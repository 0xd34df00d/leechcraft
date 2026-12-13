/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2012  Oleg Linkin
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "pintab.h"
#include <QIcon>
#include <QMenu>
#include <QPointer>
#include <QtDebug>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/iiconthememanager.h>
#include <interfaces/core/icoretabwidget.h>
#include <interfaces/core/irootwindowsmanager.h>

namespace LC::PinTab
{
	void Plugin::Init (ICoreProxy_ptr proxy)
	{
		Proxy_ = proxy;
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabAdded,
				this,
				&Plugin::HandleTabArrived);
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabMoved,
				this,
				[this] (const Util::Emitters::RootWindowsManager::TabMove& move)
				{
					HandleTabArrived (move.ToWindowIndex_, move.Tab_);
				});
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabReordered,
				this,
				&Plugin::ClampTabPosition);
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabIsRemoving,
				this,
				&Plugin::HandleTabLeaving);
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabIsMoving,
				this,
				[this] (const Util::Emitters::RootWindowsManager::TabMove& move)
				{
					HandleTabLeaving (move.FromWindowIndex_, move.Tab_);
				});
		connect (&proxy->GetRootWindowsManager ()->GetEmitter (),
				&Util::Emitters::RootWindowsManager::windowRemoved,
				this,
				[this] (int index)
				{
					auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (index);
					if (!window)
						return;

					Window2Widget2TabData_.remove (window);
				});

		CloseSide_ = proxy->GetRootWindowsManager ()->GetTabWidget (0)->GetCloseButtonPosition ();
	}

	void Plugin::SecondInit ()
	{
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.PinTab";
	}

	void Plugin::Release ()
	{
	}

	QString Plugin::GetName () const
	{
		return "PinTab";
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Support tabs pinning.");
	}

	QIcon Plugin::GetIcon () const
	{
		return Proxy_->GetIconThemeManager ()->GetPluginIcon ();
	}

	QSet<QByteArray> Plugin::GetPluginClasses () const
	{
		return { "org.LeechCraft.Core.Plugins/1.0" };
	}

	void Plugin::HandleTabArrived (int windowIndex, QWidget *tab)
	{
		if (tab->property ("SessionData/org.LeechCraft.PinTab.PinState").toBool ())
			PinTab (tab, windowIndex);
		else
			ClampTabPosition (windowIndex, tab);
	}

	void Plugin::HandleTabLeaving (int windowIndex, QWidget *tab)
	{
		if (const auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowIndex))
			delete Window2Widget2TabData_ [window].take (tab);
	}

	void Plugin::ClampTabPosition (int windowIndex, QWidget *tab)
	{
		// TODO compute the position in a typed hook before the tab is added or moved, when the core gets typed hooks
		const auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowIndex);
		const auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowIndex);
		if (!window || !tw)
			return;

		const auto& pinned = Window2Widget2TabData_.value (window);
		const auto pinnedCount = pinned.size ();
		const auto index = tw->IndexOf (tab);
		const auto isPinned = pinned.contains (tab);
		if (isPinned && index >= pinnedCount)
			tw->MoveTab (index, pinnedCount - 1);
		else if (!isPinned && index < pinnedCount)
			tw->MoveTab (index, pinnedCount);
	}

	void Plugin::PinTab (QWidget *tab, int windowIndex)
	{
		auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowIndex);
		if (!window)
			return;
		auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowIndex);
		if (!tw)
			return;

		tab->setProperty ("SessionData/org.LeechCraft.PinTab.PinState", true);

		const auto tabIndex = tw->IndexOf (tab);

		const auto closeButton = tw->TabButton (tabIndex, CloseSide_);
		tw->SetTabText (tabIndex, {});
		tw->SetTabClosable (tabIndex, false);

		Window2Widget2TabData_ [window] [tab] = closeButton;

		tw->MoveTab (tabIndex, Window2Widget2TabData_ [window].count () - 1);
	}

	void Plugin::UnPinTab (QWidget *tab, int windowIndex)
	{
		auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowIndex);
		if (!window)
			return;

		auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowIndex);
		if (!tw)
			return;

		const auto tabIndex = tw->IndexOf (tab);

		tab->setProperty ("SessionData/org.LeechCraft.PinTab.PinState", false);
		const auto closeButton = Window2Widget2TabData_ [window].take (tab);

		tw->SetTabText (tabIndex, tw->TabText (tabIndex));
		tw->SetTabClosable (tabIndex, true, closeButton);

		tw->MoveTab (tabIndex, Window2Widget2TabData_.value (window).count ());
	}

	void Plugin::hookTabContextMenuFill (const IHookProxy_ptr&,
			QMenu *menu, int index, int windowId)
	{
		auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowId);
		if (!window)
			return;
		auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowId);
		if (!tw)
			return;

		const QPointer widget { tw->Widget (index) };
		const auto findWindow = [this, widget]
		{
			return Proxy_->GetRootWindowsManager ()->GetWindowForTab (qobject_cast<ITabWidget*> (widget));
		};

		const auto action = new QAction { menu };
		if (Window2Widget2TabData_.value (window).contains (widget))
		{
			action->setText (tr ("Unpin tab"));
			action->setIcon (QIcon::fromTheme ("object-unlocked"));
			connect (action,
					&QAction::triggered,
					this,
					[=, this] { UnPinTab (widget, findWindow ()); });
		}
		else
		{
			action->setText (tr ("Pin tab"));
			action->setIcon (QIcon::fromTheme ("object-locked"));
			connect (action,
					&QAction::triggered,
					this,
					[=, this] { PinTab (widget, findWindow ()); });
		}

		menu->insertAction (tw->GetPermanentActions ().value (0), action);
	}

	void Plugin::hookTabFinishedMoving (const IHookProxy_ptr&, int index, int windowId)
	{
		auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowId);
		if (!window)
			return;

		auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowId);
		if (!tw)
			return;

		const auto widget = tw->Widget (index);
		const auto nextWidget = tw->Widget (index + 1);
		const auto prevWidget = tw->Widget (index - 1);

		if (Window2Widget2TabData_.value (window).contains (nextWidget) &&
				!Window2Widget2TabData_.value (window).contains (widget))
		{
			PinTab (widget, windowId);
			tw->MoveTab (Window2Widget2TabData_ [window].count () - 1, index);
		}
		else if (Window2Widget2TabData_ [window].contains (widget) &&
				index &&
				!Window2Widget2TabData_ [window].contains (prevWidget))
		{
			UnPinTab (widget, windowId);
			tw->MoveTab (Window2Widget2TabData_ [window].count (), index);
		}
	}

	void Plugin::hookTabSetText (const IHookProxy_ptr& proxy, int index, int windowId)
	{
		auto window = Proxy_->GetRootWindowsManager ()->GetMainWindow (windowId);
		if (!window)
			return;

		auto tw = Proxy_->GetRootWindowsManager ()->GetTabWidget (windowId);
		if (!tw)
			return;

		const auto widget = tw->Widget (index);
		if (Window2Widget2TabData_.value (window).contains (widget))
			proxy->CancelDefault ();
	}
}

LC_EXPORT_PLUGIN (leechcraft_pintab, LC::PinTab::Plugin);
