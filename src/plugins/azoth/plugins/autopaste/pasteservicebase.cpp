/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "pasteservicebase.h"
#include <QApplication>
#include <QClipboard>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <util/xpc/util.h>
#include <interfaces/azoth/iclentry.h>
#include <interfaces/azoth/imessage.h>
#include <interfaces/core/ientitymanager.h>

namespace LC::Azoth::Autopaste
{
	PasteServiceBase::PasteServiceBase (QObject *entry, QObject *parent)
	: QObject (parent)
	, Entry_ (entry)
	{
	}

	void PasteServiceBase::InitReply (QNetworkReply *reply)
	{
		reply->setParent (this);

		connect (reply,
				&QNetworkReply::finished,
				this,
				[this, reply]
				{
					HandleFinished (reply);
					deleteLater ();
				});
		connect (reply,
				&QNetworkReply::redirected,
				this,
				[this] (const QUrl& url)
				{
					FeedURL (url.toString ());
					deleteLater ();
				});
		connect (reply,
				&QNetworkReply::metaDataChanged,
				this,
				[this, reply] { HandleMetadata (reply); });
		connect (reply,
				&QNetworkReply::errorOccurred,
				this,
				[this, reply] (QNetworkReply::NetworkError error)
				{
					qWarning () << "Azoth Autopaste"
							<< "base network error:"
							<< reply->request ().url ()
							<< error;
					HandleError (error, reply);
				});
	}

	void PasteServiceBase::FeedURL (const QString& pasteUrl)
	{
		if (!Entry_)
		{
			QApplication::clipboard ()->setText (pasteUrl, QClipboard::Clipboard);
			QApplication::clipboard ()->setText (pasteUrl, QClipboard::Selection);

			const Entity& e = Util::MakeNotification (tr ("Text pasted"),
					Util::PlainTextString { tr ("Your text has been pasted: %1. The URL has "
						"been copied to the clipboard.") }
						.Arg (Util::Name (pasteUrl)),
					Priority::Info);
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);

			return;
		}

		auto entry = qobject_cast<ICLEntry*> (Entry_);
		if (!entry)
		{
			qWarning () << Q_FUNC_INFO
					<< "unable to cast"
					<< Entry_
					<< "to ICLEntry";
			return;
		}

		entry->SendMessage ({ .Body_ = pasteUrl });
	}

	void PasteServiceBase::HandleError (QNetworkReply::NetworkError error, QNetworkReply *reply)
	{
		auto message = error == QNetworkReply::ProtocolFailure ?
				tr ("Unexpected reply from the service. Maybe its support in Autopaste got oudated.") :
				reply->errorString ();

		const Entity& e = Util::MakeNotification (tr ("Text paste failure"),
				Util::PlainTextString { tr ("Couldn't paste text. %1").arg (message) },
				Priority::Critical);
		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);

		deleteLater ();
	}

	void PasteServiceBase::HandleFinished (QNetworkReply*)
	{
	}

	void PasteServiceBase::HandleMetadata (QNetworkReply*)
	{
	}
}
