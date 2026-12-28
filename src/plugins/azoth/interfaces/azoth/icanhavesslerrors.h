/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QSslError>

template<typename>
class QList;

namespace LC
{
namespace Azoth
{
	/** @brief An object whose connections can fail because of SSL errors.
	 */
	class ICanHaveSslErrors
	{
	protected:
		virtual ~ICanHaveSslErrors () = default;
	public:
		virtual QObject* GetQObject () = 0;

		/** @brief Sets the SSL errors that do not fail a connection.
		 *
		 * If the connection reported by the last `sslErrors()` had no
		 * errors other than @p errors and is still wanted, the object
		 * connects again.
		 */
		virtual void SetAcceptedSslErrors (const QList<QSslError>& errors) = 0;
	protected:
		/** @brief Notifies about a connection refused because of SSL errors.
		 *
		 * Not all of @p errors are accepted. The object does not try to
		 * connect again by itself.
		 */
		virtual void sslErrors (const QList<QSslError>& errors) = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::ICanHaveSslErrors,
		"org.LeechCraft.Azoth.ICanHaveSslErrors/1.0")
