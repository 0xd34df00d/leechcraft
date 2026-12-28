/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "embedmedia.h"
#include <QDebug>
#include <QFileInfo>
#include <QImageReader>
#include <QLabel>
#include <QProgressDialog>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/iiconthememanager.h>
#include <util/util.h>
#include <util/gui/asyncdialogs.h>
#include <util/gui/util.h>
#include <util/sll/either.h>
#include <util/sll/prelude.h>
#include <util/sll/qtutil.h>
#include <util/xpc/util.h>
#include <util/threads/coro.h>

namespace LC::Azoth::EmbedMedia
{
	void Plugin::Init (ICoreProxy_ptr)
	{
	}

	void Plugin::SecondInit ()
	{
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.Azoth.EmbedMedia";
	}

	void Plugin::Release ()
	{
	}

	QString Plugin::GetName () const
	{
		return "Azoth EmbedMedia"_qs;
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Displays media objects right in chat windows.");
	}

	QIcon Plugin::GetIcon () const
	{
		return GetProxyHolder ()->GetIconThemeManager ()->GetPluginIcon ();
	}

	QSet<QByteArray> Plugin::GetPluginClasses () const
	{
		return { "org.LeechCraft.Plugins.Azoth.Plugins.IGeneralPlugin" };
	}

	namespace
	{
		bool IsImageLink (const QUrl& url)
		{
			if (url.scheme () != "http" && url.scheme () != "https")
				return false;

			static const auto formats = Util::Map (QImageReader::supportedImageFormats (),
					[] (auto&& ba) { return std::move (ba).toLower (); });
			const auto& ext = QFileInfo { url.path () }.suffix ().toLower ();
			return formats.contains (ext);
		}

		void HandleImageData (const QByteArray& data, const QUrl& url, QWidget *parent)
		{
			const auto& px = QPixmap::fromImage (QImage::fromData (data));
			if (px.isNull ())
			{
				const auto& e = Util::MakeEntity (url, {}, FromUserInitiated | OnlyHandle);
				GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
				return;
			}

			QPoint pos;
			if (parent)
			{
				const auto& topLeft = parent->mapToGlobal (parent->geometry ().topLeft ());
				const auto& bottomRight = parent->mapToGlobal (parent->geometry ().bottomRight ());
				pos = (topLeft + bottomRight) / 2;
			}
			Util::ShowPixmapLabel (px, pos)->setWindowTitle (url.toString ());
		}

		using namespace std::chrono_literals;
		constexpr auto DialogDelay = 1s;
	}

	void Plugin::hookLinkClicked (IHookProxy_ptr proxy, QObject *chatTabObj, const QUrl& url)
	{
		const auto chatTab = qobject_cast<QWidget*> (chatTabObj);

		if (!IsImageLink (url) || !chatTab)
			return;

		proxy->CancelDefault ();

		[] (QUrl url, QWidget *chatTab) -> Util::ContextTask<>
		{
			co_await Util::AddContext { Util::CoroContext::Of (*chatTab) };

			const auto reply = GetProxyHolder ()->GetNetworkAccessManager ()->get (QNetworkRequest { url });

			QProgressDialog dia;
			dia.setMinimumDuration (std::chrono::duration_cast<std::chrono::milliseconds> (DialogDelay).count ());
			dia.setLabelText (tr ("Downloading image..."));
			QTimer::singleShot (DialogDelay, &dia, &QDialog::show);
			connect (reply,
					&QNetworkReply::metaDataChanged,
					&dia,
					[&dia, reply]
					{
						if (const auto& sizeHeader = reply->header (QNetworkRequest::ContentLengthHeader);
							sizeHeader.isValid ())
						{
							const auto size = sizeHeader.toInt ();
							dia.setMaximum (size);
							dia.setLabelText (tr ("Downloading image of %1...").arg (Util::MakePrettySize (size)));
						}
					});
			connect (reply,
					&QNetworkReply::downloadProgress,
					&dia,
					[&dia] (qint64 received, qint64 total)
					{
						dia.setMaximum (total);
						dia.setValue (received);
					});
			connect (&dia,
					&QProgressDialog::canceled,
					reply,
					&QNetworkReply::abort);

			const auto result = co_await *reply;
			if (dia.wasCanceled ())
				co_return;

			const auto data = co_await Util::WithHandler (result.ToEither ("Azoth EmbedMedia"_qs),
					[chatTab] (const QString& error)
					{
						Util::Dialogs::ShowMessageBox (QMessageBox::Critical,
								chatTab,
								"Azoth EmbedMedia"_qs,
								Util::PlainTextString { tr ("Unable to fetch the image: %1").arg (error) });
					});
			HandleImageData (data, url, chatTab);
		} (url, chatTab);
	}
}

LC_EXPORT_PLUGIN (leechcraft_azoth_embedmedia, LC::Azoth::EmbedMedia::Plugin);
