/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sslerrorshandler.h"
#include <QSslError>
#include <util/sll/util.h>
#include <util/sll/visitor.h>
#include <util/threads/coro/context.h>
#include <util/threads/coro/signal.h>
#include "components/dialogs/sslerrorsdialog.h"
#include "sslerrorschoicestorage.h"

namespace LC
{
namespace Azoth
{
	namespace
	{
		QList<QSslError> GetStoredAccepted (const SslErrorsHandler::Context_t& context)
		{
			return Util::Visit (context,
					[] (SslErrorsHandler::AccountRegistration) { return QList<QSslError> {}; },
					[] (const SslErrorsHandler::Account& acc)
					{
						return SslErrorsChoiceStorage {}.GetAccepted (acc.Id_);
					});
		}
	}

	SslErrorsHandler::SslErrorsHandler (const Context_t& context, ICanHaveSslErrors *ichse)
	: QObject { ichse->GetQObject () }
	, Context_ { context }
	, ICHSE_ { ichse }
	, Accepted_ { GetStoredAccepted (context) }
	{
		ICHSE_->SetAcceptedSslErrors (Accepted_);

		connect (ichse->GetQObject (),
				SIGNAL (sslErrors (QList<QSslError>)),
				this,
				SLOT (sslErrors (QList<QSslError>)));
	}

	void SslErrorsHandler::sslErrors (const QList<QSslError>& errors)
	{
		if (!IsAsking_)
			Ask (errors);
	}

	Util::ContextTask<void> SslErrorsHandler::Ask (QList<QSslError> errors)
	{
		co_await Util::AddContext { CoroContext_ };

		IsAsking_ = true;
		const auto guard = Util::MakeScopeGuard ([this] { IsAsking_ = false; });

		SslErrorsDialog dia { Context_, errors };
		dia.show ();
		co_await Util::Signal { dia, &QDialog::finished };

		const auto maybeAcceptance = dia.GetAcceptance ();
		if (!maybeAcceptance)
			co_return;

		for (const auto& error : errors)
			if (!Accepted_.contains (error))
				Accepted_ << error;
		ICHSE_->SetAcceptedSslErrors (Accepted_);

		if (*maybeAcceptance == SslErrorsDialog::Acceptance::Permanent)
			Util::Visit (Context_,
					[] (AccountRegistration) {},
					[&] (const Account& acc) { SslErrorsChoiceStorage {}.Accept (acc.Id_, errors); });
	}
}
}
