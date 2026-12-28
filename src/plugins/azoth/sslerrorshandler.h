/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <variant>
#include <QObject>
#include <util/threads/coro/taskfwd.h>
#include <util/threads/coro/corocontext.h>
#include <interfaces/azoth/azothcommon.h>
#include <interfaces/azoth/icanhavesslerrors.h>

namespace LC
{
namespace Azoth
{
	class SslErrorsHandler : public QObject
	{
		Q_OBJECT

	public:
		struct AccountRegistration {};
		struct Account
		{
			AccountId Id_;
			QString Name_;
		};

		using Context_t = std::variant<AccountRegistration, Account>;
	private:
		const Context_t Context_;
		ICanHaveSslErrors * const ICHSE_;

		QList<QSslError> Accepted_;
		bool IsAsking_ = false;
	public:
		SslErrorsHandler (const Context_t&, ICanHaveSslErrors*);
	private slots:
		void sslErrors (const QList<QSslError>&);
	private:
		Util::ContextTask<void> Ask (QList<QSslError>);

		LC_CORO_CONTEXT
	};
}
}
