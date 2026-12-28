/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "authenticationdialog.h"
#include <QPushButton>
#include <util/gui/util.h>

namespace LC::NamAuth
{
	namespace
	{
		void MarkRefused (QLineEdit& edit)
		{
			edit.setPalette ({});
			Util::TintPalette (&edit, Qt::red, 0.75, { QPalette::Base });
		}
	}

	AuthenticationDialog::AuthenticationDialog (const Util::RichTextString& message,
			const std::optional<Refused>& maybeRefused,
			QWidget *parent)
	: QDialog { parent }
	{
		Ui_.setupUi (this);
		Ui_.Message_->setTextFormat (Qt::RichText);
		Ui_.Message_->setText (message.ToHtml ());

		Ui_.Refused_->setVisible (maybeRefused.has_value ());
		if (maybeRefused)
		{
			Ui_.LoginEdit_->setText (maybeRefused->Login_);
			Ui_.PasswordEdit_->setText (maybeRefused->Password_);
			Ui_.SaveCredentials_->setChecked (maybeRefused->Saved_);

			for (const auto edit : { Ui_.LoginEdit_, Ui_.PasswordEdit_ })
			{
				MarkRefused (*edit);
				RefusedEdits_ << edit;
				connect (edit,
						&QLineEdit::textEdited,
						this,
						[this, edit]
						{
							edit->setPalette ({});
							RefusedEdits_.removeOne (edit);
						});
			}
		}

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

	void AuthenticationDialog::changeEvent (QEvent *event)
	{
		QDialog::changeEvent (event);

		if (event->type () == QEvent::PaletteChange)
			for (const auto edit : RefusedEdits_)
				MarkRefused (*edit);
	}
}
