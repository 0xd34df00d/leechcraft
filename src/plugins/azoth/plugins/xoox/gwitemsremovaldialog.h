/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QCoreApplication>
#include <QDialog>
#include <util/sll/trackingpointer.h>
#include "ui_gwitemsremovaldialog.h"

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	class GlooxCLEntry;

	class GWItemsRemovalDialog : public QDialog
	{
		Q_DECLARE_TR_FUNCTIONS (LC::Azoth::Xoox::GWItemsRemovalDialog)

		Ui::GWItemsRemovalDialog Ui_;
	public:
		GWItemsRemovalDialog (const QList<Util::TrackingPointer<GlooxCLEntry>>&, QWidget* = 0);
	};
}
}
}
