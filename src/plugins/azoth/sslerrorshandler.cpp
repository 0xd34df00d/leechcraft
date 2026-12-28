/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sslerrorshandler.h"
#include <algorithm>
#include <QSslError>
#include <util/sll/visitor.h>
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
		connect (ichse->GetQObject (),
				SIGNAL (sslErrors (QList<QSslError>, ICanHaveSslErrors::ISslErrorsReaction_ptr)),
				this,
				SLOT (sslErrors (QList<QSslError>, ICanHaveSslErrors::ISslErrorsReaction_ptr)));
	}

	void SslErrorsHandler::sslErrors (const QList<QSslError>& errors,
			const ICanHaveSslErrors::ISslErrorsReaction_ptr& reaction)
	{
		if (std::ranges::all_of (errors, [this] (const QSslError& error) { return Accepted_.contains (error); }))
		{
			reaction->Ignore ();
			return;
		}

		SslErrorsDialog dia { Context_, errors };
		dia.exec ();
		const auto maybeAcceptance = dia.GetAcceptance ();
		if (!maybeAcceptance)
		{
			reaction->Abort ();
			return;
		}

		for (const auto& error : errors)
			if (!Accepted_.contains (error))
				Accepted_ << error;
		reaction->Ignore ();

		if (*maybeAcceptance == SslErrorsDialog::Acceptance::Permanent)
			Util::Visit (Context_,
					[] (AccountRegistration) {},
					[&] (const Account& acc) { SslErrorsChoiceStorage {}.Accept (acc.Id_, errors); });
	}
}
}
