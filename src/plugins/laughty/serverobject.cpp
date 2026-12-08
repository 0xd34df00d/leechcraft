/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "serverobject.h"
#include <algorithm>
#include <cstring>
#include <QUrl>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QDBusArgument>
#include <util/sll/unreachable.h>
#include <util/xpc/util.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xdg/xdg.h>
#include <util/xpc/an/constants.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/iiconthememanager.h>

namespace LC
{
namespace Laughty
{
	namespace
	{
		const QByteArray LaughtyID = "org.LeechCraft.Laughty";
	}

	ServerObject::ServerObject (ICoreProxy_ptr proxy)
	: Proxy_ (proxy)
	, LastID_ (0)
	{
	}

	QStringList ServerObject::GetCapabilities () const
	{
		return
		{
			"actions",
			"body",
			"body-hyperlinks",
			"body-images",
			"body-markup",
			"persistence"
		};
	}

	namespace
	{
		Priority GetPriority (const QVariantMap& hints)
		{
			switch (hints.value ("urgency", 1).toInt ())
			{
			case 0:
				return Priority::Info;
			case 1:
				return Priority::Info;
			default:
				return Priority::Warning;
			}
		}

		std::pair<QString, QString> GetCatTypePair (const QVariantMap&)
		{
			return { AN::CatGeneric, AN::TypeGeneric };
		}
	}

	uint ServerObject::Notify (const QString& app_name, uint replaces_id,
			const QString& app_icon, QString summary, QString body,
			const QStringList& actions, const QVariantMap& hints, int expire_timeout)
	{
		const auto id = TakeId (replaces_id);

		const auto prio = GetPriority (hints);

		body.remove ("<html>");
		body.remove ("</html>");
		body = body.trimmed ().replace ('\n', "<br/>");

		const auto hasSummary = !summary.isEmpty () && summary != app_name;
		const auto& text = body.isEmpty () ?
				Util::PlainTextString { summary } :
				Util::RichTextString { hasSummary ? summary.simplified ().toHtmlEscaped () + "<br/>" + body : body };

		const auto isPersistent = !hints.value ("transient", false).toBool () && !expire_timeout;

		Entity e;
		if (isPersistent)
		{
			const auto& catTypePair = GetCatTypePair (hints);
			e = Util::MakeAN (app_name,
					text,
					prio,
					LaughtyID,
					catTypePair.first, catTypePair.second,
					QString::number (id),
					QStringList (),
					0,
					1);
		}
		else
		{
			e = Util::MakeNotification (app_name, text, prio);
			e.Additional_ [EF::NotificationId] = QString::fromLatin1 (LaughtyID) + '/' + QString::number (id);

			if (expire_timeout > 0)
				e.Additional_ ["NotificationTimeout"] = expire_timeout;
		}

		HandleActions (e, id, actions, hints);
		HandleSounds (hints);
		HandleImages (e, app_icon, hints);

		if (const auto pos = Open_.constFind (id);
			pos != Open_.cend () && pos->IsPersistent_ != isPersistent)
			Withdraw (id, Util::NotificationCloseReason::Replaced);

		const auto generation = ++LastGeneration_;
		Open_ [id] = { .Generation_ = generation, .IsPersistent_ = isPersistent };
		Util::WatchNotificationClose (e,
				this,
				[this, id, generation] (Util::NotificationCloseReason reason)
				{
					HandleClosed (id, generation, reason);
				});

		Proxy_->GetEntityManager ()->HandleEntity (e);

		return id;
	}

	bool ServerObject::CloseNotification (uint id)
	{
		return Withdraw (id, Util::NotificationCloseReason::Cancelled);
	}

	uint ServerObject::TakeId (uint replacesId)
	{
		if (replacesId)
		{
			LastID_ = std::max (LastID_, replacesId);
			return replacesId;
		}

		do
			++LastID_;
		while (!LastID_ || Open_.contains (LastID_));
		return LastID_;
	}

	bool ServerObject::Withdraw (uint id, Util::NotificationCloseReason reason)
	{
		const auto pos = Open_.find (id);
		if (pos == Open_.end ())
			return false;

		pos->OwnReason_ = std::max (pos->OwnReason_, reason);

		const auto& e = Util::MakeANCancel (LaughtyID, QString::number (id));
		Proxy_->GetEntityManager ()->HandleEntity (e);
		return true;
	}

	namespace
	{
		uint ToServerReason (Util::NotificationCloseReason reason)
		{
			switch (reason)
			{
			case Util::NotificationCloseReason::Expired:
				return 1;
			case Util::NotificationCloseReason::Dismissed:
				return 2;
			case Util::NotificationCloseReason::Cancelled:
				return 3;
			case Util::NotificationCloseReason::NotShown:
			case Util::NotificationCloseReason::Replaced:
				return 4;
			}

			Util::Unreachable ();
		}
	}

	void ServerObject::HandleClosed (uint id, quint64 generation, Util::NotificationCloseReason reason)
	{
		const auto pos = Open_.find (id);
		if (pos == Open_.end () || pos->Generation_ != generation)
			return;

		const auto serverReason = ToServerReason (std::max (pos->OwnReason_, reason));
		Open_.erase (pos);
		emit NotificationClosed (id, serverReason);
	}

	void ServerObject::HandleActions (Entity& e, uint id, const QStringList& actions, const QVariantMap& hints)
	{
		if (actions.isEmpty () || actions.size () % 2)
			return;

		using enum Util::NotificationActionHandler::Afterwards;
		const auto afterwards = hints.value ("resident", false).toBool () ? Keep : Close;

		auto nah = new Util::NotificationActionHandler (e);

		for (int i = 0; i < actions.size (); i += 2)
		{
			auto key = actions.at (i);
			nah->AddFunction (actions.at (i + 1),
					[this, key, id, afterwards]
					{
						if (!Open_.contains (id))
							return;

						emit ActionInvoked (id, key);
						if (afterwards == Close)
							Withdraw (id, Util::NotificationCloseReason::Dismissed);
					},
					afterwards);
		}
	}

	namespace
	{
		QString GetImgPath (const QVariantMap& hints)
		{
			if (hints.contains ("image-path"))
				return hints.value ("image-path").toString ();

			if (hints.contains ("image_path"))
				return hints.value ("image_path").toString ();

			return {};
		}
	}

	void ServerObject::HandleImages (Entity& e, const QString& appIcon, const QVariantMap& hints)
	{
		HandleImageData (e, hints) ||
			HandleImagePath (e, hints) ||
			HandleImageAppIcon (e, appIcon);
	}

	bool ServerObject::HandleImageData (Entity& e, const QVariantMap& hints)
	{
		const auto& dataVar = hints.value ("image-data", hints.value ("image_data", hints.value ("icon_data")));
		if (dataVar.isNull ())
			return false;

		const auto& arg = dataVar.value<QDBusArgument> ();

		int width = 0, height = 0, rowstride = 0;
		bool hasAlpha = false;
		int bps = 0, channels = 0;
		QByteArray data;

		arg.beginStructure ();
		arg >> width >> height >> rowstride >> hasAlpha >> bps >> channels >> data;
		arg.endStructure ();

		const qint64 pixelSize = hasAlpha ? 4 : 3;
		const auto rowSize = width * pixelSize;
		if (width <= 0 || height <= 0 || bps != 8 || channels != pixelSize ||
				rowstride < rowSize ||
				data.size () < rowstride * static_cast<qint64> (height - 1) + rowSize)
		{
			qWarning () << Q_FUNC_INFO
					<< "malformed image data:"
					<< width << height << rowstride << hasAlpha << bps << channels << data.size ();
			return false;
		}

		QImage img { width, height, hasAlpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888 };
		if (img.isNull ())
			return false;

		for (int y = 0; y < height; ++y)
			std::memcpy (img.scanLine (y), data.constData () + y * static_cast<qsizetype> (rowstride), rowSize);

		e.Additional_ ["NotificationPixmap"] = QPixmap::fromImage (std::move (img));
		return true;
	}

	bool ServerObject::HandleImagePath (Entity& e, const QVariantMap& hints)
	{
		auto path = GetImgPath (hints);
		if (path.isEmpty ())
			return false;

		if (QFile::exists (path))
			e.Additional_ ["NotificationPixmap"] = QPixmap (path);
		else if (path.startsWith ("file:"))
			e.Additional_ ["NotificationPixmap"] = QPixmap (QUrl (path).toLocalFile ());
		else
			return false;

		return true;
	}

	bool ServerObject::HandleImageAppIcon (Entity& e, const QString& appIcon)
	{
		if (appIcon.isEmpty ())
			return false;

		QPixmap result;

		auto icon = Proxy_->GetIconThemeManager ()->GetIcon (appIcon);
		if (!icon.isNull ())
		{
			const auto& sizes = icon.availableSizes ();
			result = icon.pixmap (sizes.value (sizes.size () - 1, QSize (48, 48)));
		}

		if (result.isNull ())
			result = Util::XDG::GetAppPixmap (appIcon);

		if (result.isNull ())
			return false;

		e.Additional_ ["NotificationPixmap"] = result;
		return true;
	}

	void ServerObject::HandleSounds (const QVariantMap& hints)
	{
		if (hints.contains ("sound-name"))
			qWarning () << Q_FUNC_INFO
					<< "sounds aren't supported yet :(";

		if (!hints.contains ("sound-file"))
			return;

		const auto& filename = hints.value ("sound-file").toString ();
		const auto& e = Util::MakeEntity (QUrl::fromLocalFile (filename),
				QString (),
				TaskParameter::Internal);
		Proxy_->GetEntityManager ()->HandleEntity (e);
	}
}
}
