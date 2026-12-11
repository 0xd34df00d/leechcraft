/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2012  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "keyboardlayoutswitcher.h"
#include <QtDebug>
#include <QWidget>
#include <util/sll/unreachable.h>
#include <util/x11/xwrapper.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/icoretabwidget.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <interfaces/ihavetabs.h>
#include "xmlsettingsmanager.h"

#include <X11/Xlib.h>
#include <X11/XKBlib.h>

namespace LC
{
namespace KBSwitch
{
	KeyboardLayoutSwitcher::KeyboardLayoutSwitcher (QObject *parent)
	: QObject { parent }
	{
		XmlSettingsManager::Instance ().RegisterObject ("SwitchingPolicy",
				this, "setSwitchingPolicy");
		setSwitchingPolicy ();

		const auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
		const auto addTab = [this] (int, QWidget *tab)
		{
			if (const auto itw = qobject_cast<ITabWidget*> (tab))
				Widget2KBLayoutIndex_.insert (itw, std::nullopt);
		};
		for (int i = 0; i < rootWM->GetWindowsCount (); ++i)
		{
			const auto tabs = rootWM->GetTabWidget (i);
			for (int j = 0; j < tabs->WidgetCount (); ++j)
				addTab (i, tabs->Widget (j));
		}
		connect (&rootWM->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabAdded,
				this,
				addTab);
		connect (&rootWM->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabIsRemoving,
				this,
				[this] (int, QWidget *tab)
				{
					Widget2KBLayoutIndex_.remove (qobject_cast<ITabWidget*> (tab));
				});
	}

	void KeyboardLayoutSwitcher::UpdateSavedState (ITabWidget *itw, int group)
	{
		switch (CurrentSwitchingPloicy_)
		{
		case SwitchingPolicy::Global:
			break;
		case SwitchingPolicy::Tab:
			if (const auto pos = Widget2KBLayoutIndex_.find (itw);
				pos != Widget2KBLayoutIndex_.end ())
				*pos = group;
			break;
		case SwitchingPolicy::Plugin:
			TabClass2KBLayoutIndex_ [itw->GetTabClassInfo ().TabClass_] = group;
			break;
		}
	}

	std::optional<int> KeyboardLayoutSwitcher::GetSavedState (ITabWidget *itw) const
	{
		using Res_t = std::optional<int>;

		switch (CurrentSwitchingPloicy_)
		{
		case SwitchingPolicy::Global:
			return {};
		case SwitchingPolicy::Tab:
			return Widget2KBLayoutIndex_.value (itw);
		case SwitchingPolicy::Plugin:
		{
			const auto& tc = itw->GetTabClassInfo ().TabClass_;
			return TabClass2KBLayoutIndex_.contains (tc) ?
					Res_t { TabClass2KBLayoutIndex_ [tc] } :
					Res_t {};
		}
		}

		Util::Unreachable ();
	}

	void KeyboardLayoutSwitcher::updateKBLayouts (QWidget *current, QWidget *prev)
	{
		if (CurrentSwitchingPloicy_ == SwitchingPolicy::Global)
			return;

		if (LastCurrentWidget_ == current)
			return;

		const auto display = Util::XWrapper::Instance ()->GetDisplay ();

		if (const auto prevItw = qobject_cast<ITabWidget*> (prev))
		{
			XkbStateRec xkbState;
			XkbGetState (display, XkbUseCoreKbd, &xkbState);
			UpdateSavedState (prevItw, xkbState.group);
		}

		LastCurrentWidget_ = current;
		if (const auto currentItw = qobject_cast<ITabWidget*> (current))
		{
			const auto xkbGroup = GetSavedState (currentItw);
			if (xkbGroup && !XkbLockGroup (display, XkbUseCoreKbd, *xkbGroup))
				qWarning () << Q_FUNC_INFO
						<< "failed to change layout for new tab"
						<< current;
		}
	}

	void KeyboardLayoutSwitcher::setSwitchingPolicy ()
	{
		const auto& propStr = XmlSettingsManager::Instance ().property ("SwitchingPolicy").toString ();
		if (propStr == "global")
			CurrentSwitchingPloicy_ = SwitchingPolicy::Global;
		else if (propStr == "plugin")
			CurrentSwitchingPloicy_ = SwitchingPolicy::Plugin;
		else if (propStr == "tab")
			CurrentSwitchingPloicy_ = SwitchingPolicy::Tab;
		else
			qWarning () << Q_FUNC_INFO
					<< "unknown property value"
					<< propStr;
	}
}
}
