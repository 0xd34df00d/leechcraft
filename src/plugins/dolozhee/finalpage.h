/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QPointer>
#include <QWizardPage>
#include <util/threads/coro/taskfwd.h>
#include "ui_finalpage.h"
#include "structures.h"

namespace LC
{
struct Entity;

namespace Dolozhee
{
	class FinalPage : public QWizardPage
	{
		Q_OBJECT

		Ui::FinalPage Ui_;
	public:
		explicit FinalPage (QWidget* = nullptr);

		void initializePage () override;
	private:
		static Util::Task<void> RunUploading (QPointer<FinalPage>);
	private slots:
		void on_Status__linkActivated (const QString&);
	};
}
}
