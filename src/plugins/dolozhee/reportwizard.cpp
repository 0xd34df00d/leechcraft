/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "reportwizard.h"
#include <QtDebug>
#include "chooseuserpage.h"
#include "userstatuspage.h"
#include "reporttypepage.h"
#include "bugreportpage.h"
#include "featurerequestpage.h"
#include "fileattachpage.h"
#include "previewpage.h"
#include "finalpage.h"

namespace LC
{
namespace Dolozhee
{
	ReportWizard::ReportWizard (QWidget *parent)
	: QWizard (parent)
	, ChooseUser_ (new ChooseUserPage ())
	, ReportType_ (new ReportTypePage ())
	, BugReportPage_ (new BugReportPage ())
	, FRPage_ (new FeatureRequestPage)
	, FilePage_ (new FileAttachPage)
	, PreviewPage_ (new PreviewPage)
	{
		setWindowTitle (tr ("Issue reporter"));

		setPage (PageID::ChooseUser, ChooseUser_);
		setPage (PageID::UserStatus, new UserStatusPage ());
		setPage (PageID::ReportType, ReportType_);
		setPage (PageID::BugDetails, BugReportPage_);
		setPage (PageID::FeatureDetails, FRPage_);
		setPage (PageID::PreviewRequestPage, PreviewPage_);
		setPage (PageID::FilePage, FilePage_);
		setPage (PageID::Final, new FinalPage ());
	}

	ChooseUserPage* ReportWizard::GetChooseUserPage () const
	{
		return ChooseUser_;
	}

	ReportTypePage* ReportWizard::GetReportTypePage () const
	{
		return ReportType_;
	}

	BugReportPage* ReportWizard::GetBugReportPage () const
	{
		return BugReportPage_;
	}

	FeatureRequestPage* ReportWizard::GetFRPage () const
	{
		return FRPage_;
	}

	FileAttachPage* ReportWizard::GetFilePage () const
	{
		return FilePage_;
	}
}
}
