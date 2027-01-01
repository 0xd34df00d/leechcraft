/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QTabBar>
#include <QHash>
#include <QPointer>

namespace LC
{
	class SeparateTabWidget;

	struct TabInfo;

	class SeparateTabBar : public QTabBar
	{
		Q_OBJECT

		bool InMove_ = false;
		bool IsAddTabButtonPressed_ = false;
		SeparateTabWidget *TabWidget_ = nullptr;

		QPoint DragStartPos_;
		QPointer<QWidget> DraggedTab_;
		std::optional<bool> CoreCouldHandleDrop_;

		QWidget *AddTabButton_ = nullptr;
		mutable QVector<int> ComputedWidths_;
	public:
		explicit SeparateTabBar (QWidget* = 0);

		void SetTabClosable (int index, bool closable, QWidget *closeButton = 0);
		void SetTabWidget (SeparateTabWidget*);

		void SetAddTabButton (QWidget*);

		QTabBar::ButtonPosition GetCloseButtonPosition () const;
	private:
		QTabBar::ButtonPosition GetAntiCloseButtonPosition () const;

		int GetTextShortfall (int index, const QSize& size) const;
		QVector<TabInfo> GetTabInfos () const;
		void UpdateComputedWidths () const;
	private slots:
		void ToggleCloseButtons () const;
	protected:
		void tabLayoutChange ();
		QSize tabSizeHint (int) const;

		void mouseReleaseEvent (QMouseEvent*);

		void mousePressEvent (QMouseEvent*);
		void mouseMoveEvent (QMouseEvent*);
		void dragEnterEvent (QDragEnterEvent*);
		void dragMoveEvent (QDragMoveEvent*);
		void dragLeaveEvent (QDragLeaveEvent*);
		void dropEvent (QDropEvent*);

		void mouseDoubleClickEvent (QMouseEvent*);

		void tabInserted (int);
		void tabRemoved (int);
	signals:
		void addDefaultTab ();
		void tabWasInserted (int);
		void tabWasRemoved (int);
		void releasedMouseAfterMove (int index);
	};
}
