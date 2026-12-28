/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QList>
#include <QObject>
#include <QSslError>

class QXmppClient;

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	class SslErrorsHandler : public QObject
	{
		Q_OBJECT

		QXmppClient& Client_;

		QList<QSslError> Accepted_;
		QList<QSslError> Refused_;
		bool IsRefusing_ = false;
	public:
		explicit SslErrorsHandler (QXmppClient&);

		void SetAccepted (const QList<QSslError>&);

		/** @brief Whether a handshake has been refused and `refused()` is yet to be emitted for it.
		 *
		 * The client reports the socket error of that handshake meanwhile.
		 */
		bool IsRefusing () const;
	private:
		void HandleSslErrors (const QList<QSslError>&);
	signals:
		/** @brief A handshake has been refused because of @p errors, and the client has been disconnected.
		 */
		void refused (const QList<QSslError>& errors);

		/** @brief The errors of the handshake refused last are all accepted now.
		 */
		void refusalLifted ();
	};
}
}
}
