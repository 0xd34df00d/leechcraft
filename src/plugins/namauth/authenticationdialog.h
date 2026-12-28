/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <variant>
#include <QCoreApplication>
#include <util/sll/richtextstring.h>
#include "ui_authenticationdialog.h"

namespace LC::NamAuth
{
	class AuthenticationDialog : public QDialog
	{
		Q_DECLARE_TR_FUNCTIONS (LC::NamAuth::AuthenticationDialog)
	public:
		struct Refused
		{
			QString Login_;
			QString Password_;
			bool Saved_;
		};

		struct Provided
		{
			QString Login_;
			QString Password_;
			bool Save_;
		};

		struct Declined {};

		using Answer = std::variant<Provided, Declined>;
	private:
		Ui::AuthenticationDialog Ui_;

		QList<QLineEdit*> RefusedEdits_;
		std::optional<Answer> Answer_;
	public:
		AuthenticationDialog (const Util::RichTextString& message,
				const std::optional<Refused>&,
				QWidget *parent = nullptr);

		std::optional<Answer> GetAnswer () const;
	protected:
		void changeEvent (QEvent*) override;
	};
}
