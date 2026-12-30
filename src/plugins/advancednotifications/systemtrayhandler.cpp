/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "systemtrayhandler.h"
#include <QApplication>
#include <QPainter>
#include <QSystemTrayIcon>
#include <interfaces/structures.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/an/constants.h>
#include <util/xpc/an/entityfields.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/iiconthememanager.h>
#include <interfaces/core/ientitymanager.h>
#include <util/gui/geometry.h>
#include <util/gui/unhoverdeletemixin.h>
#include <util/gui/util.h>
#include <util/sll/containerconversions.h>
#include <util/sll/qtutil.h>
#include <util/threads/coro/future.h>
#include <util/threads/coro.h>
#include "generalhandler.h"
#include "xmlsettingsmanager.h"
#include "visualnotificationsview.h"

namespace LC::AdvancedNotifications
{
	SystemTrayHandler::~SystemTrayHandler ()
	{
		for (const auto icon : std::as_const (Category2Icon_))
		{
			icon->hide ();
			delete icon;
		}

		qDeleteAll (Icon2NotificationView_);
		qDeleteAll (Action2NotificationView_);
	}

	NotificationMethod SystemTrayHandler::GetHandlerMethod () const
	{
		return NMTray;
	}

	void SystemTrayHandler::Handle (const Entity& e, const QList<const NotificationRule*>&)
	{
		const auto& cat = e.Additional_ [AN::EF::EventCategory].toString ();
		const auto& senderId = e.Additional_ [AN::EF::SenderID].toByteArray ();
		const auto& eventId = e.Additional_ [AN::EF::EventID].toString ();

		if (cat == AN::CatEventCancel)
		{
			if (const auto pos = Events_.find ({ senderId, eventId });
				pos != Events_.end ())
			{
				pos->Hold_.Release (Util::NotificationCloseReason::Cancelled);
				Events_.erase (pos);
				RebuildState ();
			}
			return;
		}

		const EventKey key { senderId, eventId };

		PrepareSysTrayIcon (cat);
		PrepareLCTrayAction (cat);

		auto prev = Events_.take (key);
		prev.Hold_.Release (Util::NotificationCloseReason::Replaced);
		const int delta = e.Additional_.value (AN::EF::DeltaCount, 0).toInt ();

		auto& eventData = *Events_.insert (key,
				{
					.SenderId_ = senderId,
					.EventId_ = eventId,
					.Count_ = delta ?
							prev.Count_ + delta :
							e.Additional_.value (AN::EF::Count, 1).toInt (),
					.Category_ = cat,
					.Title_ = e.Entity_.toString (),
					.Text_ = Util::GetNotificationText (e),
					.Pixmap_ = {},
					.HandlingObject_ = e.Additional_ [EF::HandlingObject].value<QObject_ptr> (),
					.Actions_ = Util::NotificationActionHandler::GetActions (e),
					.Canceller_ = Util::MakeANCancel (e),
					.Hold_ = Util::NotificationHold { e },
				});
		ExtractPixmap (eventData, e);

		RebuildState ();
	}

	namespace
	{
		QPixmap GetDefaultPixmap (Priority prio)
		{
			QLatin1String mi;
			switch (prio)
			{
			case Priority::Info:
				mi = "information"_ql;
				break;
			case Priority::Warning:
				mi = "warning"_ql;
				break;
			case Priority::Critical:
				mi = "error"_ql;
				break;
			}

			constexpr auto size = 64;
			return GetProxyHolder ()->GetIconThemeManager ()->GetIcon ("dialog-" + mi).pixmap ({ size, size });
		}

		std::optional<QPixmap> ExtractPixmapSync (const QVariant& pxVar)
		{
			if (pxVar.canConvert<QPixmap> ())
				return pxVar.value<QPixmap> ();
			if (pxVar.canConvert<QImage> ())
				return QPixmap::fromImage (pxVar.value<QImage> ());

			return {};
		}
	}

	void SystemTrayHandler::ExtractPixmap (EventData& eventData, const Entity& e)
	{
		const auto& pxVar = e.Additional_ [EF::NotificationPixmap];

		if (const auto px = ExtractPixmapSync (pxVar))
		{
			eventData.Pixmap_ = *px;
			return;
		}

		eventData.Pixmap_ = GetDefaultPixmap (e.Additional_ [EF::Priority].value<Priority> ());

		if (const auto pxGetter = pxVar.value<Util::LazyNotificationPixmap_t> ())
			FetchLazyPixmap ({ eventData.SenderId_, eventData.EventId_ }, pxGetter ());
	}

	Util::ContextTask<void> SystemTrayHandler::FetchLazyPixmap (EventKey key, Util::NotificationPixmapTask_t pxTask)
	{
		co_await Util::AddContext { CoroContext_ };

		const auto& px = co_await pxTask;
		if (!px)
			co_return;

		const auto pos = Events_.find (key);
		if (pos == Events_.end ())
			co_return;

		pos->Pixmap_ = QPixmap::fromImage (*px);
		RebuildState ();
	}

	namespace
	{
		QIcon GetIconForCategory (const QString& cat)
		{
			static const QMap<QString, QString> cat2iconName
			{
				{ AN::CatDownloads, "folder-downloads" },
				{ AN::CatIM, "mail-unread-new" },
				{ AN::CatOrganizer, "view-calendar" },
				{ AN::CatGeneric, "preferences-desktop-notification-bell" },
				{ AN::CatPackageManager, "system-software-update" },
				{ AN::CatMediaPlayer, "applications-multimedia" },
				{ AN::CatTerminal, "utilities-terminal" },
				{ AN::CatNews, "view-pim-news" },
			};

			auto name = cat2iconName.value (cat);
			if (name.isEmpty ())
			{
				qWarning () << Q_FUNC_INFO
						<< "no icon for category"
						<< cat;
				name = "dialog-information"_ql;
			}

			return GetProxyHolder ()->GetIconThemeManager ()->GetIcon (name);
		}

		void ShowVNV (VisualNotificationsView *view, const QList<EventData>& events)
		{
			if (!view->isVisible ())
			{
				view->SetEvents (events);
				view->move (Util::FitRectScreen (QCursor::pos (), view->size ()));
			}
			view->setVisible (!view->isVisible ());
		}
	}

	VisualNotificationsView* SystemTrayHandler::CreateVisualNotificationView ()
	{
		const auto vnv = new VisualNotificationsView { GetProxyHolder () };
		connect (vnv,
				&VisualNotificationsView::actionTriggered,
				this,
				&SystemTrayHandler::HandleActionTriggered);
		connect (vnv,
				&VisualNotificationsView::dismissEvent,
				this,
				&SystemTrayHandler::DismissNotification);
		return vnv;
	}

	void SystemTrayHandler::PrepareSysTrayIcon (const QString& category)
	{
#ifndef Q_OS_MACOS
		if (Category2Icon_.contains (category))
			return;

		const auto trayIcon = new QSystemTrayIcon (Util::FixupTrayIcon (GetIconForCategory (category)));
		Category2Icon_ [category] = trayIcon;

		connect (trayIcon,
				&QSystemTrayIcon::activated,
				this,
				[this, trayIcon] (QSystemTrayIcon::ActivationReason reason)
				{
					if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::Context)
						ShowVNV (Icon2NotificationView_ [trayIcon], EventsForIcon_ [trayIcon]);
				});

		const auto vnv = CreateVisualNotificationView ();
		Icon2NotificationView_ [trayIcon] = vnv;

		if (XmlSettingsManager::Instance ().property ("HideOnHoverOut").toBool ())
			new Util::UnhoverDeleteMixin (vnv, SLOT (hide ()));
#endif
	}

	void SystemTrayHandler::PrepareLCTrayAction (const QString& category)
	{
		if (Category2Action_.contains (category))
			return;

		const auto action = new QAction (GetIconForCategory (category), category, this);
		Category2Action_ [category] = action;

		connect (action,
				&QAction::triggered,
				this,
				[this, action]
				{
					ShowVNV (Action2NotificationView_ [action], EventsForAction_ [action]);
				});

		emit gotActions ({ action }, ActionsEmbedPlace::LCTray);

		const auto vnv = CreateVisualNotificationView ();
		Action2NotificationView_ [action] = vnv;

		if (XmlSettingsManager::Instance ().property ("HideOnHoverOut").toBool ())
			new Util::UnhoverDeleteMixin (vnv, SLOT (hide ()));
	}

	void SystemTrayHandler::RebuildState ()
	{
		auto icons2hide = Util::AsSet (Category2Icon_);
		auto actsDel = Util::AsSet (Category2Action_);

		EventsForIcon_.clear ();
		EventsForAction_.clear ();

		QSet<QSystemTrayIcon*> visibleIcons;
		QSet<QAction*> actsUpd;

		for (const auto& data : std::as_const (Events_))
		{
			const auto icon = Category2Icon_.value (data.Category_);
			if (icon)
			{
				icons2hide.remove (icon);
				visibleIcons << icon;
			}

			QAction *action = Category2Action_ [data.Category_];
			actsDel.remove (action);
			actsUpd << action;

			EventsForAction_ [action] << data;

			if (icon)
				EventsForIcon_ [icon] << data;
		}

		for (const auto icon : Category2Icon_)
		{
			const auto view = Icon2NotificationView_ [icon];
			if (!view->isVisible ())
				continue;

			const auto& events = EventsForIcon_ [icon];
			view->SetEvents (events);
			if (events.isEmpty ())
				view->hide ();
		}

		for (const auto action : Category2Action_)
		{
			const auto view = Action2NotificationView_ [action];
			if (!view->isVisible ())
				continue;

			const auto& events = EventsForAction_ [action];
			view->SetEvents (events);
			if (events.isEmpty ())
				view->hide ();
		}

		for (const auto icon : visibleIcons)
		{
			if (!icon->isVisible ())
				icon->show ();
			UpdateSysTrayIcon (icon);
		}

		for (const auto action : actsUpd)
			UpdateTrayAction (action);

		for (const auto icon : icons2hide)
			icon->hide ();

		for (const auto action : actsDel)
		{
			Category2Action_.remove (Category2Action_.key (action));
			EventsForAction_.remove (action);
			delete Action2NotificationView_.take (action);
		}
		qDeleteAll (actsDel);
	}

	template<typename T>
	void SystemTrayHandler::UpdateIcon (T iconable, const QString& category)
	{
		QIcon icon = GetIconForCategory (category);
		if (!XmlSettingsManager::Instance ()
				.property ("EnableCounter." + category.toLatin1 ()).toBool ())
		{
			iconable->setIcon (icon);
			return;
		}

		int eventCount = std::accumulate (Events_.begin (), Events_.end (), 0,
				[&category] (int acc, const EventData& event)
				{
					return event.Category_ == category ?
							acc + event.Count_ :
							acc;
				});

		const auto& palette = QGuiApplication::palette ();

		auto font = QGuiApplication::font ();
		font.setItalic (true);

		QIcon withText;
		for (const auto& size : icon.availableSizes ())
		{
			const auto& px = icon.pixmap (size);
			const auto& overlaid = Util::DrawOverlayText (px,
					QString::number (eventCount), font,
					QPen (palette.color (QPalette::ButtonText)),
					QBrush (palette.color (QPalette::Button)));
			withText.addPixmap (overlaid);
		}

		iconable->setIcon (withText);
	}

	void SystemTrayHandler::UpdateSysTrayIcon (QSystemTrayIcon *trayIcon)
	{
		UpdateIcon (trayIcon, Category2Icon_.key (trayIcon));
	}

	void SystemTrayHandler::UpdateTrayAction (QAction *action)
	{
		UpdateIcon (action, Category2Action_.key (action));
	}

	void SystemTrayHandler::HandleActionTriggered (const EventKey& event, int index)
	{
		const auto pos = Events_.find (event);
		if (pos == Events_.end ())
		{
			qWarning () << "no such event" << event.SenderId_ << event.EventId_;
			return;
		}

		const auto closes = pos->Actions_.at (index).Afterwards_ == Util::NotificationActionHandler::Afterwards::Close;
		QMetaObject::invokeMethod (this,
				[handler = pos->HandlingObject_, hold = pos->Hold_, index, closes] mutable
				{
					if (closes)
						hold.Release (Util::NotificationCloseReason::Dismissed);
					QMetaObject::invokeMethod (handler.get (),
							"notificationActionTriggered",
							Q_ARG (int, index));
				},
				Qt::QueuedConnection);
	}

	void SystemTrayHandler::DismissNotification (const EventKey& key)
	{
		const auto pos = Events_.find (key);
		if (pos == Events_.end ())
			return;

		pos->Hold_.Release (Util::NotificationCloseReason::Dismissed);
		GetProxyHolder ()->GetEntityManager ()->HandleEntity (pos->Canceller_);
	}
}
