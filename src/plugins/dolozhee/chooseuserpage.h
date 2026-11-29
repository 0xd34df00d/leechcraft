/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QWizardPage>
#include "ui_chooseuserpage.h"

namespace LC
{
struct Entity;

namespace Dolozhee
{
	class ChooseUserPage : public QWizardPage
	{
		Q_OBJECT

		Ui::ChooseUserPage Ui_;
	public:
		enum class User
		{
			Anonymous,
			New,
			Existing
		};

		explicit ChooseUserPage (QWidget* = nullptr);

		void initializePage () override;
		int nextId () const override;
		bool isComplete () const override;

		User GetUser () const;
		QString GetLogin () const;
		QString GetPassword () const;
		QString GetEmail () const;
		QString GetFirstName () const;
		QString GetLastName () const;
	private:
		QByteArray GetPassKey () const;
		void SaveCredentials ();
	};
}
}
