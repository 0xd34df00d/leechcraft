/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "kinotifywidget.h"
#include <algorithm>
#include <cmath>
#include <QApplication>
#include <QMouseEvent>
#include <QPainterPath>
#include <QTimer>
#include <QState>
#include <QPropertyAnimation>
#include <QFinalState>
#include <QMainWindow>
#include <QPushButton>
#include <QAbstractTextDocumentLayout>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextOption>
#include <util/gui/geometry.h>
#include <util/sll/qtutil.h>
#include <util/xpc/util.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <interfaces/core/ientitymanager.h>
#include "xmlsettingsmanager.h"

namespace LC::Kinotify
{
	KinotifyWidget::KinotifyWidget (int timeout, QWidget *widget)
	: QWidget (widget)
	{
		Ui_.setupUi (this);

#ifndef Q_OS_MAC
		setWindowFlags (Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
#else
		setWindowFlags (Qt::SubWindow | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
		setAttribute (Qt::WA_ShowWithoutActivating);
#endif

		setAttribute (Qt::WA_DeleteOnClose);

		connect (Ui_.Body_,
				&QLabel::linkActivated,
				Ui_.Body_,
				[] (const QString& link)
				{
					const auto& e = Util::MakeEntity (QUrl { link },
							{},
							FromUserInitiated | OnlyHandle);
					GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
				});

		auto showStartState = new QState { &Machine_ };
		auto showFinishState = new QState { &Machine_ };
		auto closeStartState = new QState { &Machine_ };
		auto closeFinishState = new QState { &Machine_ };
		auto finalState = new QFinalState { &Machine_ };

		auto opacityAmination = new QPropertyAnimation (this, "opacity", this);
		const auto AnimationTime = 300;
		opacityAmination->setDuration (AnimationTime);

		const auto startOpacity = windowOpacity ();
		const auto endOpacity = 0.8;
		showStartState->assignProperty (this, "opacity", startOpacity);
		showFinishState->assignProperty (this, "opacity", endOpacity);
		closeStartState->assignProperty (this, "opacity", endOpacity);
		closeFinishState->assignProperty (this, "opacity", startOpacity);

		showStartState->addTransition (showFinishState);
		showFinishState->addTransition (this,
				&KinotifyWidget::initiateCloseNotification,
				closeStartState);
		closeStartState->addTransition (closeFinishState);
		closeFinishState->addTransition (closeFinishState,
				&QState::propertiesAssigned,
				finalState);

		Machine_.addDefaultAnimation (opacityAmination);
		Machine_.setInitialState (showStartState);

		connect (&Machine_,
				&QStateMachine::finished,
				this,
				&QObject::deleteLater);

		CloseTimer_.setSingleShot (true);
		CloseTimer_.setInterval (timeout);
		connect (&CloseTimer_,
				&QTimer::timeout,
				this,
				[this] { StartClosing (Util::NotificationCloseReason::Expired); });
		connect (showFinishState,
				&QState::entered,
				&CloseTimer_,
				qOverload<> (&QTimer::start));
		connect (closeStartState,
				&QState::entered,
				this,
				[this] { IsClosing_ = true; });
	}

	KinotifyWidget::~KinotifyWidget ()
	{
		for (auto& hold : Holds_)
			hold.Release (CloseReason_);
	}

	QString KinotifyWidget::GetTitle () const
	{
		return Title_;
	}

	Util::RichTextString KinotifyWidget::GetBody () const
	{
		return Body_;
	}

	void KinotifyWidget::SetContent (const QString& title, const Util::RichTextString& body)
	{
		Title_ = title;
		Body_ = body;
	}

	void KinotifyWidget::SetPixmap (QPixmap px)
	{
		Pixmap_ = std::move (px);
		Ui_.Image_->setPixmap (Pixmap_);
	}

	void KinotifyWidget::showEvent (QShowEvent*)
	{
		SetWidgetPlace ();
	}

	void KinotifyWidget::mouseReleaseEvent (QMouseEvent *event)
	{
		QWidget::mouseReleaseEvent (event);
		if (!event->isAccepted ())
			StartClosing (Util::NotificationCloseReason::Dismissed);
	}

	void KinotifyWidget::PrepareNotification ()
	{
		SetData ();

		show ();
		Machine_.start ();
	}

	bool KinotifyWidget::BumpAliveness ()
	{
		if (IsClosing_)
			return false;

		if (CloseTimer_.isActive ())
			CloseTimer_.start ();
		return true;
	}

	void KinotifyWidget::Dismiss ()
	{
		StartClosing (Util::NotificationCloseReason::Cancelled);

		// a machine that has not started yet takes no signals
		if (!Machine_.isRunning ())
		{
			IsClosing_ = true;
			deleteLater ();
		}
	}

	void KinotifyWidget::SetActions (const QList<Util::NotificationActionHandler::Action>& actions,
			QObject_ptr object)
	{
		Actions_ = actions;
		ActionHandler_ = std::move (object);
	}

	void KinotifyWidget::Hold (const QString& notificationId, Util::NotificationHold hold)
	{
		Holds_.insert (notificationId, std::move (hold));
	}

	bool KinotifyWidget::IsHolding (const QString& notificationId) const
	{
		return Holds_.contains (notificationId);
	}

	bool KinotifyWidget::IsHoldingNotOnly (const QString& notificationId) const
	{
		return Holds_.size () > Holds_.count (notificationId);
	}

	void KinotifyWidget::Release (const QString& notificationId, Util::NotificationCloseReason reason)
	{
		Holds_.take (notificationId).Release (std::max (CloseReason_, reason));
	}

	namespace
	{
		QRect PreferredGeometry ()
		{
			if (XmlSettingsManager::Instance ().property ("FollowMouse").toBool ())
				return Util::AvailableGeometry (QCursor::pos ());

			const auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
			return rootWM->GetPreferredWindow ()->screen ()->availableGeometry ();
		}

		int GetUnwrappedWidth (const QString& html, const QFont& font)
		{
			QTextDocument doc;
			doc.setDefaultFont (font);
			doc.setDocumentMargin (0);
			doc.setHtml (html);
			return static_cast<int> (std::ceil (doc.idealWidth ()));
		}

		int FindEndOfLastFittingLine (const QTextDocument& doc, int maxHeight)
		{
			int end = 0;
			for (auto block = doc.begin (); block.isValid (); block = block.next ())
			{
				const auto blockTop = doc.documentLayout ()->blockBoundingRect (block).top ();
				const auto layout = block.layout ();
				for (int i = 0; i < layout->lineCount (); ++i)
				{
					const auto line = layout->lineAt (i);
					if (blockTop + line.y () + line.height () > maxHeight)
						return end;
					end = block.position () + line.textStart () + line.textLength ();
				}
			}
			return end;
		}

		void DropTrailingSpaces (QTextCursor& cursor)
		{
			while (cursor.position () > 0 && cursor.document ()->characterAt (cursor.position () - 1).isSpace ())
				cursor.deletePreviousChar ();
		}

		QString ElideToHeight (const QString& html, const QFont& font, int width, int maxHeight)
		{
			QTextDocument doc;
			doc.setDefaultFont (font);
			doc.setDocumentMargin (0);
			auto option = doc.defaultTextOption ();
			option.setWrapMode (QTextOption::WordWrap);
			doc.setDefaultTextOption (option);
			doc.setHtml (html);
			doc.setTextWidth (width);

			QTextCursor cursor { &doc };
			cursor.setPosition (FindEndOfLastFittingLine (doc, maxHeight));
			cursor.movePosition (QTextCursor::End, QTextCursor::KeepAnchor);
			cursor.removeSelectedText ();

			const auto& ellipsis = u"…"_qs;
			DropTrailingSpaces (cursor);
			cursor.insertText (ellipsis);
			while (doc.size ().height () > maxHeight && cursor.position () > 1)
			{
				cursor.deletePreviousChar ();
				cursor.deletePreviousChar ();
				DropTrailingSpaces (cursor);
				cursor.insertText (ellipsis);
			}
			return doc.toHtml ();
		}
	}

	void KinotifyWidget::SetData ()
	{
		Ui_.Title_->setText ("<h3>" + Title_.toHtmlEscaped () + "</h3>");
		Ui_.Body_->setText (Body_.ToHtml ());
		Ui_.Image_->setPixmap (Pixmap_);

		for (int i = 0; i < Actions_.size (); ++i)
		{
			auto button = new QPushButton { Actions_ [i].Name_ };
			Ui_.ButtonsLayout_->addWidget (button);
			connect (button,
					&QPushButton::released,
					this,
					[this, i]
					{
						if (Actions_ [i].Afterwards_ == Util::NotificationActionHandler::Afterwards::Close)
							StartClosing (Util::NotificationCloseReason::Dismissed);
						QMetaObject::invokeMethod (ActionHandler_.get (),
								"notificationActionTriggered",
								Qt::QueuedConnection,
								Q_ARG (int, i));
					});
		}

		const auto& geometry = PreferredGeometry ();
		const auto maxWidth = geometry.width () / 3;
		constexpr auto maxLineChars = 80;
		const auto lineWidth = std::min (GetUnwrappedWidth (Body_.ToHtml (), Ui_.Body_->font ()),
				maxLineChars * Ui_.Body_->fontMetrics ().averageCharWidth ());

		const auto& theseMargins = layout ()->contentsMargins ();
		const auto layoutPixels = Ui_.TopDisplayLayout_->spacing () + theseMargins.left () + theseMargins.right ();
		const auto targetWidth = std::max (lineWidth + Ui_.Image_->width () + layoutPixels, width ());
		const auto popupWidth = std::min (targetWidth, maxWidth);

		auto popupHeight = heightForWidth (popupWidth);
		const auto bodyWidth = popupWidth - Ui_.Image_->width () - layoutPixels;
		const auto bodyHeight = Ui_.Body_->heightForWidth (bodyWidth);
		const auto heightAroundBody = popupHeight - bodyHeight;
		constexpr auto guaranteedBodyLines = 10;
		const auto lineHeight = static_cast<int> (std::ceil (QFontMetricsF { Ui_.Body_->font () }.height ()));
		const auto maxBodyHeight = std::clamp (guaranteedBodyLines * lineHeight,
				geometry.height () / 3 - heightAroundBody,
				geometry.height () - heightAroundBody);
		if (bodyHeight > maxBodyHeight)
		{
			Ui_.Body_->setText (ElideToHeight (Body_.ToHtml (), Ui_.Body_->font (), bodyWidth, maxBodyHeight));
			layout ()->activate ();
			popupHeight = heightForWidth (popupWidth);
		}
		setFixedSize (popupWidth, popupHeight);
	}

	void KinotifyWidget::SetWidgetPlace ()
	{
		QPainterPath path;
		const auto& theseMargins = layout ()->contentsMargins ();
		path.addRoundedRect (rect (), theseMargins.left (), theseMargins.top (), Qt::AbsoluteSize);
		setMask (QRegion { path.toFillPolygon ().toPolygon () });

		const auto& geometry = PreferredGeometry ();

		QPoint point;
		const auto& placeStr = XmlSettingsManager::Instance ().property ("NotifyPosition").toString ();
		const auto margin = 20;
		if (placeStr.startsWith ("Top"_ql))
			point.setY (geometry.top () + margin);
		else
			point.setY (geometry.bottom () - margin);

		if (placeStr.endsWith ("Left"_ql))
			point.setX (geometry.left () + margin);
		else
			point.setX (geometry.right () - margin);

		QRect place (Util::FitRectScreen (point, size (), Util::FitFlag::NoOverlap), size ());
		setGeometry (place);
	}

	void KinotifyWidget::SetOpacity (qreal value)
	{
		setWindowOpacity (value);
		update ();
	}

	void KinotifyWidget::StartClosing (Util::NotificationCloseReason reason)
	{
		CloseReason_ = std::max (CloseReason_, reason);
		emit initiateCloseNotification ();
	}
}
