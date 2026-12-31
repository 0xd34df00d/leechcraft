/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/


#pragma once

#include <QMultiHash>
#include <QStateMachine>
#include <QTimer>
#include <util/sll/richtextstring.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/notificationclose.h>
#include "ui_kinotifywidget.h"

using QObject_ptr = std::shared_ptr<QObject>;

namespace LC::Kinotify
{
	class KinotifyWidget : public QWidget
	{
		Q_OBJECT
		Q_PROPERTY (qreal opacity READ windowOpacity WRITE SetOpacity)

		Ui::KinotifyWidget Ui_;

		QString Title_;
		Util::RichTextString Body_;
		QPixmap Pixmap_;
		QList<Util::NotificationActionHandler::Action> Actions_;

		QTimer CloseTimer_;
		bool IsClosing_ = false;
		QStateMachine Machine_;
		QObject_ptr ActionHandler_;

		QMultiHash<QString, Util::NotificationHold> Holds_;
		Util::NotificationCloseReason CloseReason_ = Util::NotificationCloseReason::NotShown;
	public:
		explicit KinotifyWidget (int timeout, QWidget *widget = nullptr);
		~KinotifyWidget () override;

		QString GetTitle () const;
		Util::RichTextString GetBody () const;

		void SetContent (const QString&, const Util::RichTextString&);
		void SetPixmap (QPixmap);
		void SetActions (const QList<Util::NotificationActionHandler::Action>&, QObject_ptr);

		void Hold (const QString& notificationId, Util::NotificationHold);
		bool IsHolding (const QString& notificationId) const;
		bool IsHoldingNotOnly (const QString& notificationId) const;
		void Release (const QString& notificationId, Util::NotificationCloseReason);

		void PrepareNotification ();
		bool BumpAliveness ();
		void Dismiss ();
	protected:
		void showEvent (QShowEvent*) override;
		void mouseReleaseEvent (QMouseEvent*) override;
	private:
		void SetData ();
		void SetWidgetPlace ();

		void SetOpacity (qreal);

		void StartClosing (Util::NotificationCloseReason);
	signals:
		void initiateCloseNotification ();
	};
}
