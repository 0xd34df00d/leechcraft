/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "reportwizard.h"
#include <QtDebug>
#include <interfaces/core/icoreproxy.h>
#include <util/sll/qtutil.h>
#include <util/threads/coro.h>
#include "chooseuserpage.h"
#include "userstatuspage.h"
#include "reporttypepage.h"
#include "bugreportpage.h"
#include "featurerequestpage.h"
#include "fileattachpage.h"
#include "previewpage.h"
#include "finalpage.h"
#include "util.h"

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

	Util::ContextTask<Util::NetworkResult> ReportWizard::PostRequest (const QString& address,
			const QByteArray& data, const QByteArray& contentType)
	{
		const auto& user = ChooseUser_->GetLogin ().toUtf8 ();
		const auto& pass = ChooseUser_->GetPassword ().toUtf8 ();

		auto headers = GetStandardHeaders ();
		headers.append (QHttpHeaders::WellKnownHeader::ContentType, contentType);
		headers.append (QHttpHeaders::WellKnownHeader::Authorization, "Basic " + (user + ':' + pass).toBase64 ());
		QNetworkRequest req { QUrl { "https://dev.leechcraft.org"_ql + address } };
		req.setHeaders (std::move (headers));

		co_return co_await *GetProxyHolder ()->GetNetworkAccessManager ()->post (req, data);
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
