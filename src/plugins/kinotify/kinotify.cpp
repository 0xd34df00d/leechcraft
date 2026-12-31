/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "kinotify.h"
#include <algorithm>
#include <utility>
#include <QIcon>
#include <util/xpc/util.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/notificationclose.h>
#include <util/sll/void.h>
#include <util/sll/qtutil.h>
#include <util/threads/coro.h>
#include <util/xpc/entityconstants.h>
#include <interfaces/entitytesthandleresult.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/iiconthememanager.h>
#include "kinotifywidget.h"
#include "xmlsettingsmanager.h"
#include "fswinwatcher.h"

namespace LC::Kinotify
{
	void Plugin::Init (ICoreProxy_ptr)
	{
		SettingsDialog_ = std::make_shared<Util::XmlSettingsDialog> ();
		SettingsDialog_->RegisterObject (&XmlSettingsManager::Instance (),
				QStringLiteral ("kinotifysettings.xml"));

		connect (SettingsDialog_.get (),
				&Util::XmlSettingsDialog::pushButtonClicked,
				this,
				[this] (const QString& name)
				{
					if (name == "TestNotification"_ql)
						TestNotification ();
				});
	}

	void Plugin::SecondInit ()
	{
	}

	void Plugin::Release ()
	{
		const auto notifications = std::exchange (ActiveNotifications_, {});
		qDeleteAll (notifications);
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.Kinotify";
	}

	QString Plugin::GetName () const
	{
		return QStringLiteral ("Kinotify");
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Fancy Kinetic notifications.");
	}

	QIcon Plugin::GetIcon () const
	{
		return GetProxyHolder ()->GetIconThemeManager ()->GetPluginIcon ();
	}

	EntityTestHandleResult Plugin::CouldHandle (const Entity& e) const
	{
		const bool isNotification = e.Mime_ == LC::Mimes::Notification &&
				!Util::GetNotificationText (e).IsEmpty ();
		const bool could = isNotification || e.Mime_ == LC::Mimes::NotificationClose;
		return could ?
				EntityTestHandleResult (EntityTestHandleResult::PHigh) :
				EntityTestHandleResult ();
	}

	namespace
	{
		QString GetPriorityIconName (Priority prio)
		{
			switch (prio)
			{
			case Priority::Warning:
				return QStringLiteral ("dialog-warning");
			case Priority::Critical:
				return QStringLiteral ("dialog-error");
			default:
				return QStringLiteral ("dialog-information");
			}
		}

		Util::ContextTask<void> OverridePixmap (KinotifyWidget *notificationWidget, const QVariant& notifVar, Priority prio)
		{
			if (auto pixmap = notifVar.value<QPixmap> ();
				!pixmap.isNull ())
			{
				notificationWidget->SetPixmap (std::move (pixmap));
				co_return;
			}

			if (auto image = notifVar.value<QImage> ();
				!image.isNull ())
			{
				notificationWidget->SetPixmap (QPixmap::fromImage (std::move (image)));
				co_return;
			}

			const auto& icon = GetProxyHolder ()->GetIconThemeManager ()->GetIcon (GetPriorityIconName (prio));
			const auto prioritySize = 128;
			notificationWidget->SetPixmap (icon.pixmap ({ prioritySize, prioritySize }));

			if (const auto pxTaskGetter = notifVar.value<Util::LazyNotificationPixmap_t> ())
			{
				co_await Util::AddContext { Util::CoroContext::Of (*notificationWidget) };
				if (const auto px = co_await pxTaskGetter ())
					notificationWidget->SetPixmap (QPixmap::fromImage (*px));
			}
		}
	}

	void Plugin::Handle (Entity e)
	{
		if (e.Mime_ == LC::Mimes::NotificationClose)
		{
			Close (e.Entity_.toString ());
			return;
		}

		const auto& notifyId = e.Additional_ [LC::EF::NotificationId].toString ();

		if (XmlSettingsManager::Instance ().property ("RespectFullscreen").toBool () &&
				IsCurrentWindowFullScreen ())
		{
			if (const auto vacatedPos = ReleaseReplaced (notifyId);
				vacatedPos != ActiveNotifications_.end ())
				Dismiss (vacatedPos);
			return;
		}

		auto prio = e.Additional_ [LC::EF::Priority].value<Priority> ();

		const Util::NotificationHold hold { e };
		const auto vacatedPos = ReleaseReplaced (notifyId);

		const auto& header = e.Entity_.toString ();
		const auto& text = Util::GetNotificationText (e);
		const auto hasSameData = [&header, &text] (const KinotifyWidget *w)
				{ return w->GetTitle () == header && w->GetBody () == text; };
		if (vacatedPos != ActiveNotifications_.end ())
		{
			if (hasSameData (*vacatedPos) && (*vacatedPos)->BumpAliveness ())
			{
				(*vacatedPos)->Hold (notifyId, hold);
				return;
			}
		}
		else
			for (const auto popup : std::as_const (ActiveNotifications_))
				if (hasSameData (popup) && popup->BumpAliveness ())
				{
					popup->Hold (notifyId, hold);
					return;
				}

		const auto defaultTimeout = XmlSettingsManager::Instance ().property ("MessageTimeout").toInt () * 1000;
		const auto timeout = e.Additional_.value (LC::EF::NotificationTimeout, defaultTimeout).toInt ();

		auto notificationWidget = new KinotifyWidget (timeout);
		notificationWidget->Hold (notifyId, hold);

		if (const auto& actions = Util::NotificationActionHandler::GetActions (e);
			!actions.isEmpty ())
			notificationWidget->SetActions (actions, e.Additional_ [LC::EF::HandlingObject].value<QObject_ptr> ());

		connect (notificationWidget,
				&QObject::destroyed,
				this,
				[this, notificationWidget]
				{
					const auto wasDisplayed = ActiveNotifications_.value (0) == notificationWidget;
					ActiveNotifications_.removeOne (notificationWidget);
					if (wasDisplayed && !ActiveNotifications_.isEmpty ())
						ActiveNotifications_.first ()->PrepareNotification ();
				});

		notificationWidget->SetContent (header, text);
		OverridePixmap (notificationWidget, e.Additional_ [LC::EF::NotificationPixmap], prio);

		if (vacatedPos == ActiveNotifications_.end ())
		{
			ActiveNotifications_ << notificationWidget;
			if (ActiveNotifications_.size () == 1)
				notificationWidget->PrepareNotification ();
		}
		else
		{
			(*vacatedPos)->deleteLater ();
			*vacatedPos = notificationWidget;
			if (vacatedPos == ActiveNotifications_.begin ())
				notificationWidget->PrepareNotification ();
		}
	}

	QList<KinotifyWidget*>::iterator Plugin::FindHolder (const QString& notifyId)
	{
		return notifyId.isEmpty () ?
				ActiveNotifications_.end () :
				std::ranges::find_if (ActiveNotifications_,
						[&notifyId] (const KinotifyWidget *popup) { return popup->IsHolding (notifyId); });
	}

	QList<KinotifyWidget*>::iterator Plugin::ReleaseReplaced (const QString& notifyId)
	{
		const auto pos = FindHolder (notifyId);
		if (pos == ActiveNotifications_.end ())
			return pos;

		const auto isHoldingNotOnly = (*pos)->IsHoldingNotOnly (notifyId);
		(*pos)->Release (notifyId, Util::NotificationCloseReason::Replaced);
		return isHoldingNotOnly ? ActiveNotifications_.end () : pos;
	}

	void Plugin::Close (const QString& notifyId)
	{
		const auto pos = FindHolder (notifyId);
		if (pos == ActiveNotifications_.end ())
			return;

		if ((*pos)->IsHoldingNotOnly (notifyId))
			(*pos)->Release (notifyId, Util::NotificationCloseReason::Cancelled);
		else
			Dismiss (pos);
	}

	void Plugin::Dismiss (QList<KinotifyWidget*>::iterator pos)
	{
		const auto popup = *pos;
		if (pos != ActiveNotifications_.begin ())
			ActiveNotifications_.erase (pos);
		popup->Dismiss ();
	}

	Util::XmlSettingsDialog_ptr Plugin::GetSettingsDialog () const
	{
		return SettingsDialog_;
	}

	void Plugin::TestNotification ()
	{
		auto e = Util::MakeNotification (tr ("Test notification"),
				Util::RichTextString { tr ("This is a <em>test</em> notification body that will soon disappear.") },
				Priority::Info);
		auto nah = new Util::NotificationActionHandler { e };
		nah->AddFunction (tr ("An action"), [] {});
		nah->AddFunction (tr ("Another action"), [] {});
		Handle (e);
	}
}

LC_EXPORT_PLUGIN (leechcraft_kinotify, LC::Kinotify::Plugin);
