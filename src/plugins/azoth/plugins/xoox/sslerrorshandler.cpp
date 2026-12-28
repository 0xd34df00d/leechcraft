/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sslerrorshandler.h"
#include <algorithm>
#include <QTimer>
#include <QXmppClient.h>

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	SslErrorsHandler::SslErrorsHandler (QXmppClient& client)
	: QObject { &client }
	, Client_ { client }
	{
		connect (&client,
				&QXmppClient::sslErrors,
				this,
				&SslErrorsHandler::HandleSslErrors);
		connect (&client,
				&QXmppClient::connected,
				this,
				[this] { Refused_.clear (); });
	}

	namespace
	{
		bool AreAllAccepted (const QList<QSslError>& errors, const QList<QSslError>& accepted)
		{
			return std::ranges::all_of (errors, [&] (const QSslError& error) { return accepted.contains (error); });
		}
	}

	void SslErrorsHandler::SetAccepted (const QList<QSslError>& accepted)
	{
		Accepted_ = accepted;

		if (Refused_.isEmpty () || !AreAllAccepted (Refused_, Accepted_))
			return;

		Refused_.clear ();
		emit refusalLifted ();
	}

	bool SslErrorsHandler::IsRefusing () const
	{
		return IsRefusing_;
	}

	void SslErrorsHandler::HandleSslErrors (const QList<QSslError>& errors)
	{
		if (AreAllAccepted (errors, Accepted_))
		{
			// the client reads this once its signal returns
			Client_.configuration ().setIgnoreSslErrors (true);
			QTimer::singleShot (0, this, [this] { Client_.configuration ().setIgnoreSslErrors (false); });
			return;
		}

		IsRefusing_ = true;
		// the client emits `sslErrors` again when it is disconnected inside the signal
		QTimer::singleShot (0,
				this,
				[this, errors]
				{
					IsRefusing_ = false;
					Client_.disconnectFromServer ();
					Refused_ = errors;
					emit refused (errors);
				});
	}
}
}
}
