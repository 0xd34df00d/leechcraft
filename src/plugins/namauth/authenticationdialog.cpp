/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "authenticationdialog.h"
#include <QPushButton>

namespace LC::NamAuth
{
	AuthenticationDialog::AuthenticationDialog (const QString& message,
			const QString& login,
			const QString& password,
			QWidget *parent)
	: QDialog { parent }
	{
		Ui_.setupUi (this);
		Ui_.Message_->setText (message);
		Ui_.LoginEdit_->setText (login);
		Ui_.PasswordEdit_->setText (password);

		Ui_.ButtonBox_->button (QDialogButtonBox::Cancel)->
				setToolTip (tr ("Do not ask again until LeechCraft is restarted."));
		connect (Ui_.ButtonBox_,
				&QDialogButtonBox::accepted,
				this,
				[this]
				{
					Answer_ = Provided
					{
						.Login_ = Ui_.LoginEdit_->text (),
						.Password_ = Ui_.PasswordEdit_->text (),
						.Save_ = Ui_.SaveCredentials_->isChecked (),
					};
					accept ();
				});
		connect (Ui_.ButtonBox_,
				&QDialogButtonBox::rejected,
				this,
				[this]
				{
					Answer_ = Declined {};
					reject ();
				});
	}

	std::optional<AuthenticationDialog::Answer> AuthenticationDialog::GetAnswer () const
	{
		return Answer_;
	}
}
