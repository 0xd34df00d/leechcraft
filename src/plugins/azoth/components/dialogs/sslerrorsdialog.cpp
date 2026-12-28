/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sslerrorsdialog.h"
#include <QSslError>
#include <util/network/sslerror2treeitem.h>
#include <util/sll/richtextstring.h>
#include <util/sll/visitor.h>

namespace LC
{
namespace Azoth
{
	SslErrorsDialog::SslErrorsDialog (const SslErrorsHandler::Context_t& context,
			const QList<QSslError>& errors, QWidget *parent)
	: QDialog { parent }
	{
		Ui_.setupUi (this);

		const auto& contextDescr = Util::Visit (context,
				[] (SslErrorsHandler::AccountRegistration) -> Util::RichTextString
				{
					return Util::PlainTextString { tr ("SSL errors occured during account registration.") };
				},
				[] (const SslErrorsHandler::Account& acc)
				{
					return Util::PlainTextString { tr ("SSL errors occured for account %1.") }
							.Arg (Util::Name (acc.Name_));
				});
		Ui_.ContextText_->setTextFormat (Qt::RichText);
		Ui_.ContextText_->setText (contextDescr.ToHtml ());

		for (const auto& error : errors)
			Ui_.ErrorsTree_->addTopLevelItem (Util::SslError2TreeItem (error));

		Ui_.ErrorsTree_->expandAll ();
		Ui_.ErrorsTree_->resizeColumnToContents (0);
	}

	bool SslErrorsDialog::ShouldRememberChoice () const
	{
		return Ui_.RememberChoice_->checkState () == Qt::Checked;
	}
}
}
