/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "tabmanager.h"
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QtDebug>
#include <interfaces/ihavetabs.h>
#include <util/sll/exceptions.h>
#include "core.h"
#include "xmlsettingsmanager.h"
#include "separatetabwidget.h"
#include "mainwindow.h"
#include "newtabmenumanager.h"
#include "mainwindowmenumanager.h"

using namespace LC;

TabManager::TabManager (SeparateTabWidget *tabWidget, MainWindow *window, QObject *parent)
: QObject (parent)
, TabWidget_ (tabWidget)
, Window_ (window)
, Tracker_ { *tabWidget, *window }
{
	connect (&Tracker_,
			&TabTracker::currentChanged,
			this,
			[this] (QWidget *current, QWidget *previous)
			{
				InvalidateName ();
				emit currentTabChanged (current, previous);
			});
	connect (&Tracker_,
			&TabTracker::currentChanged,
			tabWidget,
			&SeparateTabWidget::currentChanged);

	for (int i = 0; i < TabWidget_->WidgetCount (); ++i)
		OriginalTabNames_ << TabWidget_->TabText (i);

	connect (TabWidget_,
			SIGNAL (tabCloseRequested (int)),
			this,
			SLOT (remove (int)));
	connect (TabWidget_,
			SIGNAL (tabWasMoved (int, int)),
			this,
			SLOT (handleMoveHappened (int, int)));

	QAction *closeAllButCurrent = new QAction (tr ("Close all but this"),
			this);
	connect (closeAllButCurrent,
			SIGNAL (triggered ()),
			this,
			SLOT (handleCloseAllButCurrent ()));
	closeAllButCurrent->setProperty ("ActionIcon", "tab-close-other");
	TabWidget_->AddAction2TabBar (closeAllButCurrent);
}

QWidget* TabManager::GetCurrentWidget () const
{
	return TabWidget_->CurrentWidget ();
}

QWidget* TabManager::GetWidget (int position) const
{
	return TabWidget_->Widget (position);
}

int TabManager::GetWidgetCount () const
{
	return TabWidget_->WidgetCount ();
}

void TabManager::rotateLeft ()
{
	int index = TabWidget_->CurrentIndex ();
	if (index)
		TabWidget_->SetCurrentTabByIndex (index - 1);
	else
		TabWidget_->SetCurrentTabByIndex (TabWidget_->WidgetCount () - 1);
}

void TabManager::rotateRight ()
{
	int index = TabWidget_->CurrentIndex ();
	if (index < TabWidget_->WidgetCount () - 1)
		TabWidget_->SetCurrentTabByIndex (index + 1);
	else
		TabWidget_->SetCurrentTabByIndex (0);
}

void TabManager::navigateToTabNumber ()
{
	int n = sender ()->property ("TabNumber").toInt ();
	if (n >= TabWidget_->WidgetCount ())
		return;

	TabWidget_->SetCurrentTabByIndex (n);
}

void TabManager::ForwardKeyboard (QKeyEvent *key)
{
	if (!Events_.contains (key))
	{
		Events_ << key;
		if (TabWidget_->CurrentWidget ())
			QCoreApplication::sendEvent (TabWidget_->CurrentWidget (), key);
	}
	Events_.removeAll (key);
}

void TabManager::add (const QString& name, QWidget *contents)
{
	add (name, contents, QIcon ());
}

void TabManager::add (const QString& name, QWidget *contents,
		QIcon icon)
{
	if (icon.isNull ())
	{
		ITabWidget *itw = qobject_cast<ITabWidget*> (contents);
		if (!itw)
		{
			qWarning () << Q_FUNC_INFO
					<< contents
					<< "doesn't implement ITabWidget";
			return;
		}
		icon = itw->GetTabClassInfo ().Icon_;

		if (itw->GetTabClassInfo ().Features_ & TFSingle)
			Core::Instance ().GetNewTabMenuManager ()->HideAction (itw);
	}

	Insert (name, contents, icon);
}

void TabManager::Insert (const QString& name, QWidget *contents, const QIcon& icon)
{
	if (XmlSettingsManager::Instance ()->
			property ("OpenTabNext").toBool ())
	{
		const auto current = TabWidget_->CurrentWidget ();
		const int position = current ? TabWidget_->IndexOf (current) + 1 : TabWidget_->WidgetCount ();
		OriginalTabNames_.insert (position, name);
		TabWidget_->InsertTab (position,
				contents,
				icon,
				name);
	}
	else
	{
		OriginalTabNames_ << name;
		TabWidget_->AddTab (contents, icon, name);
	}
	InvalidateName ();
}

void TabManager::remove (QWidget *contents)
{
	if (!TabWidget_->WidgetCount ())
		return;

	const int tabNumber = FindTabForWidget (contents);
	if (tabNumber == -1)
		return;

	OriginalTabNames_.removeAt (tabNumber);
	TabWidget_->RemoveTab (tabNumber);
	InvalidateName ();

	const auto itw = qobject_cast<ITabWidget*> (contents);
	if (!itw)
	{
		qWarning () << contents << "doesn't implement ITabWidget";
		return;
	}

	const auto& features = itw->GetTabClassInfo ().Features_;
	if (features & TFSingle)
		Core::Instance ().GetNewTabMenuManager ()->SingleRemoved (itw);
	if (features & TFByDefault)
		Core::Instance ().GetNewTabMenuManager ()->ToggleHide (itw, true);
}

void TabManager::MoveTabTo (TabManager& target, QWidget *tab)
{
	const auto tabNumber = FindTabForWidget (tab);
	if (tabNumber < 0)
	{
		qWarning () << Q_FUNC_INFO
				<< "unknown tab"
				<< tab;
		return;
	}

	const auto& icon = TabWidget_->TabIcon (tabNumber);
	const auto& name = OriginalTabNames_.takeAt (tabNumber);
	TabWidget_->RemoveTab (tabNumber);
	InvalidateName ();

	target.Insert (name, tab, icon);
}

void TabManager::remove (int index)
{
	if (!TabWidget_->WidgetCount ())
		return;

	QWidget *widget = TabWidget_->Widget (index);
	ITabWidget *itw =
		qobject_cast<ITabWidget*> (widget);
	if (!itw)
	{
		qWarning () << Q_FUNC_INFO
				<< widget
				<< "doesn't implement ITabWidget";
		return;
	}

	try
	{
		itw->Remove ();
	}
	catch (...)
	{
		qWarning () << "failed to remove" << widget << Util::DescribeCurrentException ();
	}
}

void TabManager::removeByContents (QWidget *contents)
{
	remove (TabWidget_->IndexOf (contents));
}

void TabManager::changeTabName (QWidget *contents, const QString& name)
{
	int tabNumber = FindTabForWidget (contents);
	if (tabNumber == -1)
		return;

	if (TabWidget_->TabText (tabNumber) == name)
		return;

	TabWidget_->SetTabText (tabNumber, name);
	OriginalTabNames_ [tabNumber] = name;
	InvalidateName ();
}

void TabManager::changeTabIcon (QWidget *contents, const QIcon& icon)
{
	int tabNumber = FindTabForWidget (contents);
	if (tabNumber == -1)
		return;
	TabWidget_->SetTabIcon (tabNumber, icon);
}

void TabManager::bringToFront (QWidget *widget) const
{
	if (TabWidget_->IndexOf (widget) != -1)
	{
		TabWidget_->SetCurrentTab (widget);
		Window_->showMain ();
	}
}

void TabManager::handleMoveHappened (int from, int to)
{
	OriginalTabNames_.move (from, to);
	InvalidateName ();
}

void TabManager::handleCloseAllButCurrent ()
{
	QAction *act = qobject_cast<QAction*> (sender ());
	if (!act)
	{
		qWarning () << Q_FUNC_INFO
			<< "sender is not a QAction*"
			<< sender ();
		return;
	}

	if (TabWidget_->GetLastContextMenuTab () < 0)
		return;

	for (int i = TabWidget_->WidgetCount () - 1; i >= 0; --i)
		if (i != TabWidget_->GetLastContextMenuTab ())
			remove (i);
}

int TabManager::FindTabForWidget (QWidget *widget) const
{
	return TabWidget_->IndexOf (widget);
}

void TabManager::InvalidateName ()
{
	int ci = TabWidget_->CurrentIndex ();
	if (ci >= 0 && ci < TabWidget_->WidgetCount ())
		Window_->SetAdditionalTitle (OriginalTabNames_.at (ci));
	else
		Window_->SetAdditionalTitle (QString ());
}

QStringList TabManager::GetOriginalNames () const
{
	return OriginalTabNames_;
}

void TabManager::SetOriginalNames (const QStringList& names)
{
	OriginalTabNames_ = names;
}
