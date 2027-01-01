/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "separatetabbar.h"
#include <utility>
#include <QMouseEvent>
#include <QStyle>
#include <QStylePainter>
#include <QStyleOption>
#include <QApplication>
#include <QMimeData>
#include <QDrag>
#include <QtDebug>
#include <util/gui/util.h>
#include <util/sll/prelude.h>
#include <interfaces/ihavetabs.h>
#include <interfaces/idndtab.h>
#include "core.h"
#include "coreproxy.h"
#include "entitymanager.h"
#include "rootwindowsmanager.h"
#include "separatetabwidget.h"

namespace LC
{
	SeparateTabBar::SeparateTabBar (QWidget *parent)
	: QTabBar (parent)
	{
		setObjectName ("org_LeechCraft_MainWindow_CentralTabBar");
		setExpanding (false);
		setContextMenuPolicy (Qt::CustomContextMenu);
		setElideMode (Qt::ElideRight);
		setDocumentMode (true);

		setAcceptDrops (true);
		setMovable (true);
		setUsesScrollButtons (true);

		addTab (QString ());

		connect (this,
				&SeparateTabBar::currentChanged,
				this,
				&SeparateTabBar::ToggleCloseButtons);
	}

	void SeparateTabBar::SetTabClosable (int index, bool closable, QWidget *closeButton)
	{
		if (index < 0 ||
				index >= count ())
		{
			qWarning () << Q_FUNC_INFO
					<< "invalid index "
					<< index;
			return;
		}

		setTabButton (index, GetCloseButtonPosition (), closable ? closeButton : nullptr);
	}

	void SeparateTabBar::SetTabWidget (SeparateTabWidget *widget)
	{
		TabWidget_ = widget;
	}

	void SeparateTabBar::SetAddTabButton (QWidget *w)
	{
		AddTabButton_ = w;
		setTabButton (count () - 1, GetAntiCloseButtonPosition (), w);
	}

	QTabBar::ButtonPosition SeparateTabBar::GetCloseButtonPosition () const
	{
		return static_cast<QTabBar::ButtonPosition> (style ()->
				styleHint (QStyle::SH_TabBar_CloseButtonPosition));
	}

	QTabBar::ButtonPosition SeparateTabBar::GetAntiCloseButtonPosition () const
	{
		return GetCloseButtonPosition () == QTabBar::LeftSide ?
				QTabBar::RightSide :
				QTabBar::LeftSide;
	}

	struct TabInfo
	{
		int Idx_;
		int WidthHint_;
	};

	// QMacStyle's size hints are too narrow for its own tab layout, so the text would get elided
	int SeparateTabBar::GetTextShortfall (int index, const QSize& size) const
	{
		QStyleOptionTab opt;
		initStyleOption (&opt, index);
		opt.rect = QRect { {}, size };
		opt.text = tabText (index);
		if (opt.text.isEmpty ())
			return 0;

		const auto textWidth = fontMetrics ().size (Qt::TextShowMnemonic, opt.text).width ();
		const auto& textRect = style ()->subElementRect (QStyle::SE_TabBarTabText, &opt, this);
		return std::max (0, textWidth - textRect.width ());
	}

	QVector<TabInfo> SeparateTabBar::GetTabInfos () const
	{
		const auto maxTabWidth = width () / 4;
		const auto cnt = count ();

		QVector<TabInfo> infos;
		for (int i = 0; i < cnt - 1; ++i)
		{
			const auto& hint = QTabBar::tabSizeHint (i);
			auto hintedWidth = hint.width () + GetTextShortfall (i, hint);

			if (const auto button = tabButton (i, GetCloseButtonPosition ()))
				if (!button->isVisible ())
					hintedWidth -= button->width ();

			infos.push_back ({
					i,
					std::min (hintedWidth, maxTabWidth)
				});
		}
		std::sort (infos.begin (), infos.end (), Util::ComparingBy (&TabInfo::WidthHint_));

		return infos;
	}

	void SeparateTabBar::UpdateComputedWidths () const
	{
		auto infos = GetTabInfos ();

		ComputedWidths_.resize (infos.size ());

		const auto btnWidth = QTabBar::tabSizeHint (count () - 1).width ();

		auto remainder = width () - btnWidth;

		while (!infos.isEmpty ())
		{
			auto currentMax = remainder / infos.size ();
			if (infos.front ().WidthHint_ > currentMax)
				break;

			const auto& info = infos.front ();
			remainder -= info.WidthHint_;
			ComputedWidths_ [info.Idx_] = info.WidthHint_;
			infos.pop_front ();
		}

		if (infos.isEmpty ())
			return;

		const auto uniform = remainder / infos.size ();
		for (const auto& info : infos)
			ComputedWidths_ [info.Idx_] = uniform;
	}

	void SeparateTabBar::ToggleCloseButtons () const
	{
		const bool widthsEmpty = ComputedWidths_.isEmpty ();
		if (widthsEmpty)
			UpdateComputedWidths ();

		const auto current = currentIndex ();
		for (int i = 0, cnt = count () - 1; i < cnt; ++i)
		{
			const auto button = tabButton (i, GetCloseButtonPosition ());
			if (!button)
				continue;

			const auto visible = i == current ||
					button->width () * 2.5 < ComputedWidths_.value (i);
			button->setVisible (visible);
		}

		if (widthsEmpty)
			ComputedWidths_.clear ();
	}

	void SeparateTabBar::tabLayoutChange ()
	{
		ComputedWidths_.clear ();
		QTabBar::tabLayoutChange ();
	}

	QSize SeparateTabBar::tabSizeHint (int index) const
	{
		auto result = QTabBar::tabSizeHint (index);
		if (index == count () - 1)
			return result;

		if (ComputedWidths_.isEmpty ())
		{
			UpdateComputedWidths ();
			ToggleCloseButtons ();
		}

		result.setWidth (ComputedWidths_.value (index));
		return result;
	}

	void SeparateTabBar::mouseReleaseEvent (QMouseEvent *event)
	{
		const auto wasAddTabButtonPressed = event->button () == Qt::LeftButton &&
				std::exchange (IsAddTabButtonPressed_, false);
		if (tabAt (event->pos ()) == count () - 1)
			switch (event->button ())
			{
			case Qt::LeftButton:
				if (!wasAddTabButtonPressed)
					break;
				emit addDefaultTab ();
				return;
			case Qt::MiddleButton:
				return;
			default:
				break;
			}

		if (InMove_)
		{
			emit releasedMouseAfterMove (currentIndex ());
			InMove_ = false;
			emit currentChanged (currentIndex ());
		}

		QTabBar::mouseReleaseEvent (event);
	}

	void SeparateTabBar::mousePressEvent (QMouseEvent *event)
	{
		if (event->button () == Qt::LeftButton)
		{
			IsAddTabButtonPressed_ = tabAt (event->pos ()) == count () - 1;
			if (IsAddTabButtonPressed_)
				return;
		}

		setMovable (QApplication::keyboardModifiers () == Qt::NoModifier);

		if (event->button () == Qt::LeftButton)
		{
			DragStartPos_ = event->pos ();
			DraggedTab_ = TabWidget_->Widget (tabAt (DragStartPos_));
		}
		QTabBar::mousePressEvent (event);
	}

	void SeparateTabBar::mouseMoveEvent (QMouseEvent *event)
	{
		if (isMovable ())
		{
			const auto indexBefore = TabWidget_->IndexOf (DraggedTab_);
			QTabBar::mouseMoveEvent (event);
			if (TabWidget_->IndexOf (DraggedTab_) != indexBefore)
				InMove_ = true;
			return;
		}

		if (!(event->buttons () & Qt::LeftButton) || IsAddTabButtonPressed_)
			return;

		if ((event->pos () - DragStartPos_).manhattanLength () < QApplication::startDragDistance ())
			return;

		const auto widget = DraggedTab_.data ();
		const int dragIdx = TabWidget_->IndexOf (widget);
		if (dragIdx < 0)
			return;

		auto itw = qobject_cast<ITabWidget*> (widget);
		if (!itw)
		{
			qWarning () << Q_FUNC_INFO
					<< "widget at"
					<< dragIdx
					<< "doesn't implement ITabWidget";
			return;
		}

		auto px = widget->grab ();
		px = px.scaledToWidth (px.width () / 2, Qt::SmoothTransformation);

		auto idt = qobject_cast<IDNDTab*> (widget);
		const auto isReordering = !idt || QApplication::keyboardModifiers () == Qt::ControlModifier;

		auto data = new QMimeData ();
		if (isReordering)
		{
			data->setData ("x-leechcraft/tab-drag-action", "reordering");
			data->setData ("x-leechcraft/tab-tabclass", itw->GetTabClassInfo ().TabClass_);
		}
		else
			idt->FillMimeData (data);

		auto drag = new QDrag (this);
		drag->setMimeData (data);
		drag->setPixmap (px);
		drag->exec (isReordering ? Qt::MoveAction : Qt::CopyAction);
	}

	namespace
	{
		bool IsTabReordering (const QMimeData& data)
		{
			return data.data ("x-leechcraft/tab-drag-action") == "reordering";
		}

		IDNDTab* GetDndTab (const SeparateTabWidget& tabs, int index)
		{
			return qobject_cast<IDNDTab*> (tabs.Widget (index));
		}

		bool CouldDropOnTab (const IDNDTab *tab, const QMimeData& data)
		{
			return tab && tab->CouldHandleDrop (data);
		}

		bool TryDropOnTab (IDNDTab *tab, const QMimeData& data)
		{
			return CouldDropOnTab (tab, data) && tab->HandleDrop (data);
		}
	}

	void SeparateTabBar::dragEnterEvent (QDragEnterEvent *event)
	{
		CoreCouldHandleDrop_ = CouldHandleDroppedData (*event->mimeData ());

		// Qt delivers drag moves only after an accepted enter, and the moves
		// are where the hovered tab gets activated and asked about the drop.
		event->acceptProposedAction ();
	}

	void SeparateTabBar::dragMoveEvent (QDragMoveEvent *event)
	{
		event->ignore ();

		const auto tabIdx = tabAt (event->position ().toPoint ());
		const auto isAddTabButton = tabIdx == count () - 1;

		const auto& data = *event->mimeData ();
		if (IsTabReordering (data))
		{
			const auto source = qobject_cast<SeparateTabBar*> (event->source ());
			const auto isOverTab = tabIdx >= 0 && !isAddTabButton;
			if (source && (source != this || isOverTab))
				event->acceptProposedAction ();
			return;
		}

		if (tabIdx >= 0 && !isAddTabButton)
			TabWidget_->SetCurrentTabByIndex (tabIdx);

		if (CouldDropOnTab (GetDndTab (*TabWidget_, tabIdx), data) || CoreCouldHandleDrop_.value ())
			Util::AcceptEventAsCopy (*event);
	}

	void SeparateTabBar::dragLeaveEvent (QDragLeaveEvent*)
	{
		CoreCouldHandleDrop_.reset ();
	}

	void SeparateTabBar::dropEvent (QDropEvent *event)
	{
		CoreCouldHandleDrop_.reset ();

		const int to = tabAt (event->position ().toPoint ());
		const auto& data = *event->mimeData ();
		if (IsTabReordering (data))
		{
			const auto source = qobject_cast<SeparateTabBar*> (event->source ());
			const auto tab = source ? source->DraggedTab_.data () : nullptr;
			const auto isOverTab = to >= 0 && to != count () - 1;
			if (!source || source->TabWidget_->IndexOf (tab) < 0 || (source == this && !isOverTab))
				return;

			if (source != this)
			{
				const auto rootWM = Core::Instance ().GetRootWindowsManager ();
				rootWM->MoveTab ({
						.Tab_ = tab,
						.ToWindowIndex_ = rootWM->GetTabWidgetIndex (TabWidget_),
					});
			}

			const int from = TabWidget_->IndexOf (tab);
			const int lastIdx = count () - 2;
			const int target = isOverTab ? std::min (to, lastIdx) : lastIdx;
			if (from < 0 || (source == this && from == target))
				return;

			if (from != target)
				moveTab (from, target);
			emit releasedMouseAfterMove (target);
			TabWidget_->SetCurrentTab (tab);
			event->acceptProposedAction ();
			return;
		}

		if (TryDropOnTab (GetDndTab (*TabWidget_, to), data) || HandleDroppedData (data))
			Util::AcceptEventAsCopy (*event);
	}

	void SeparateTabBar::mouseDoubleClickEvent (QMouseEvent *event)
	{
		QWidget::mouseDoubleClickEvent (event);
		if (tabAt (event->pos ()) == -1)
			emit addDefaultTab ();
	}

	void SeparateTabBar::tabInserted (int index)
	{
		QTabBar::tabInserted (index);
		emit tabWasInserted (index);
	}

	void SeparateTabBar::tabRemoved (int index)
	{
		QTabBar::tabRemoved (index);
		emit tabWasRemoved (index);
	}
}
