/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "finalpage.h"
#include <QtDebug>
#include <QFileInfo>
#include <QDomDocument>
#include <util/sll/qtutil.h>
#include <util/sys/mimedetector.h>
#include <util/threads/coro.h>
#include <util/threads/coro/asdomdocument.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/util.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include "reportwizard.h"
#include "reporttypepage.h"
#include "bugreportpage.h"
#include "featurerequestpage.h"
#include "xmlgenerator.h"
#include "fileattachpage.h"
#include "chooseuserpage.h"
#include "util.h"

namespace LC
{
namespace Dolozhee
{
	FinalPage::FinalPage (QWidget *parent)
	: QWizardPage (parent)
	{
		Ui_.setupUi (this);
		Ui_.UploadProgress_->hide ();
	}

	namespace
	{
		struct Credentials
		{
			QString Login_;
			QString Password_;
		};

		struct Report
		{
			Credentials Credentials_;
			ReportTypePage::Type Type_;
			ReportTypePage::Priority Priority_;
			int Category_;
			QString Title_;
			QString Description_;
			QList<FileInfo> Files_;
		};

		Report CollectReport (const ReportWizard& wiz)
		{
			const auto userPage = wiz.GetChooseUserPage ();
			const auto typePage = wiz.GetReportTypePage ();
			const auto type = typePage->GetReportType ();

			QString title;
			QString desc;
			switch (type)
			{
			case ReportTypePage::Type::Bug:
				title = wiz.GetBugReportPage ()->GetTitle ();
				desc = wiz.GetBugReportPage ()->GetText ();
				break;
			case ReportTypePage::Type::Feature:
				title = wiz.GetFRPage ()->GetTitle ();
				desc = wiz.GetFRPage ()->GetText ();
				break;
			}

			QList<FileInfo> files;
			for (const auto& file : wiz.GetFilePage ()->GetFiles ())
				files.push_back ({ file, QString (), QString (), QString () });

			return
			{
				.Credentials_ = { userPage->GetLogin (), userPage->GetPassword () },
				.Type_ = type,
				.Priority_ = typePage->GetPriority (),
				.Category_ = typePage->GetCategoryID (),
				.Title_ = title,
				.Description_ = desc,
				.Files_ = files,
			};
		}

		Util::ContextTask<Util::NetworkResult> PostRequest (const Credentials& creds,
				const QString& address, const QByteArray& data, const QByteArray& contentType)
		{
			const auto& user = creds.Login_.toUtf8 ();
			const auto& pass = creds.Password_.toUtf8 ();

			auto headers = GetStandardHeaders ();
			headers.append (QHttpHeaders::WellKnownHeader::ContentType, contentType);
			headers.append (QHttpHeaders::WellKnownHeader::Authorization, "Basic " + (user + ':' + pass).toBase64 ());
			QNetworkRequest req { QUrl { "https://dev.leechcraft.org"_ql + address } };
			req.setHeaders (std::move (headers));

			co_return co_await *GetProxyHolder ()->GetNetworkAccessManager ()->post (req, data);
		}

		using UploadFileResult_t = Util::Either<QString, FileInfo>;

		Util::ContextTask<UploadFileResult_t> UploadFile (FileInfo pending,
				Credentials creds, std::invocable<QString> auto progressReporter)
		{
			const auto& filename = QFileInfo { pending.Name_ }.fileName ();

			QFile file { pending.Name_ };
			if (!file.open (QIODevice::ReadOnly))
			{
				qWarning () << "unable to open" << filename << file.errorString ();
				co_return Util::Left { FinalPage::tr ("Unable to open %1: %2.").arg (filename, file.errorString ()) };
			}

			progressReporter (FinalPage::tr ("Sending %1...").arg ("<em>" + filename + "</em>"));

			const auto reply = co_await PostRequest (creds, "/uploads.xml",
					file.readAll (),
					"application/octet-stream");
			const auto data = co_await WithHandler (reply.ToEither (),
					[&filename] (const QString& err) { return FinalPage::tr ("Unable to upload %1: %2.").arg (filename, err); });
			const auto doc = co_await Util::AsDomDocument { data, FinalPage::tr ("Unable to parse server reply.") };
			pending.Token_ = doc.documentElement ().firstChildElement ("token").text ();
			co_return pending;
		}

		struct Error { QString Message_; };
		struct IssueId { QString Id_; };

		using IssueCreationResult = Util::Either<Error, IssueId>;

		Util::ContextTask<IssueCreationResult> CreateIssue (QByteArray issueXml, Credentials creds)
		{
			const auto reply = co_await PostRequest (creds, "/issues.xml",
					issueXml,
					"application/xml");
			const auto data = co_await WithHandler (reply.ToEither (),
					[] (const QString& err) { return Error { err }; });
			const auto doc = co_await Util::AsDomDocument { data, FinalPage::tr ("Unable to parse server reply.") };
			const auto& id = doc.documentElement ().firstChildElement ("id").text ();
			if (id.isEmpty ())
			{
				qWarning () << "no issue ID" << data;
				co_return Util::Left { Error { FinalPage::tr ("The server hasn't returned the issue ID.") } };
			}

			co_return IssueId { id };
		}

		struct UploadResult
		{
			QStringList FileUploadErrors_ {};
			IssueCreationResult IssueCreationResult_;
		};

		Util::ContextTask<UploadResult> UploadPending (Report report, std::invocable<QString> auto progressReporter)
		{
			QList<UploadFileResult_t> uploadResults;
			uploadResults.reserve (report.Files_.size ());
			for (const auto& curUpload : report.Files_)
				uploadResults << co_await UploadFile (curUpload, report.Credentials_, progressReporter);
			auto [uploadErrors, uploadedFiles] = Util::Partition (uploadResults);

			Util::MimeDetector detector;
			for (auto& item : uploadedFiles)
				item.Mime_ = detector (item.Name_);

			progressReporter (FinalPage::tr ("Transmitting information..."));

			const auto& data = XMLGenerator ().CreateIssue (report.Title_, report.Description_,
					report.Category_, report.Type_, report.Priority_, uploadedFiles);
			const auto result = co_await CreateIssue (data, report.Credentials_);
			co_return { uploadErrors, result };
		}
	}

	void FinalPage::initializePage ()
	{
		RunUploading (this);
	}

	namespace
	{
		QString MakeStatusMessage (const UploadResult& result)
		{
			return Util::Visit (result.IssueCreationResult_,
					[fileErrors = result.FileUploadErrors_] (const IssueId& id)
					{
						auto text = FinalPage::tr ("Report has been sent successfully. Thanks for your time!") +
								"<br />"_ql +
								(FinalPage::tr ("Your issue number is %1. You can view it here:") +
									" <a href='https://dev.leechcraft.org/issues/%1'>#%1</a>.<br/>"_ql +
									FinalPage::tr ("You can also track it via an Atom feed reader:") +
									" <a href='https://dev.leechcraft.org/issues/%1.atom'>Atom</a>."_ql).arg (id.Id_);
						if (!fileErrors.isEmpty ())
						{
							text += "<br /><br />"_ql;
							text += FinalPage::tr ("Although, sadly, the following files couldn't be uploaded:");
							text += "<ul><li>" + fileErrors.join ("</li><li>"_ql) + "</li></ul>";
						}
						return text;
					},
					[] (const Error& err)
					{
						return FinalPage::tr ("I'm very sorry to say that, but seems like "
								"we're unable to handle your report at the time :(") +
								"<br />" +
								err.Message_;
					});
		}

		void NotifyResult (const UploadResult& result)
		{
			const auto iem = GetProxyHolder ()->GetEntityManager ();
			Util::Visit (result.IssueCreationResult_,
					[&] (const IssueId& id)
					{
						auto text = FinalPage::tr ("Your report has been sent, the issue number is %1.").arg (id.Id_);
						if (!result.FileUploadErrors_.isEmpty ())
						{
							text += u' ';
							text += result.FileUploadErrors_.join (u' ');
						}

						auto e = Util::MakeNotification ("Dolozhee"_qs, Util::PlainTextString { text }, Priority::Info);
						const auto nah = new Util::NotificationActionHandler { e };
						nah->AddFunction (FinalPage::tr ("Open"),
								[iem, url = QUrl { "https://dev.leechcraft.org/issues/"_qs + id.Id_ }]
								{
									iem->HandleEntity (Util::MakeEntity (url, {}, OnlyHandle | FromUserInitiated));
								});
						iem->HandleEntity (e);
					},
					[&] (const Error& err)
					{
						const Util::PlainTextString text { FinalPage::tr ("Unable to send your report: %1").arg (err.Message_) };
						iem->HandleEntity (Util::MakeNotification ("Dolozhee"_qs, text, Priority::Critical));
					});
		}
	}

	Util::Task<void> FinalPage::RunUploading (QPointer<FinalPage> page)
	{
		const auto setStatus = [page] (const QString& text)
		{
			if (page)
				page->Ui_.Status_->setText (text);
		};

		const auto wiz = static_cast<ReportWizard*> (page->wizard ());
		wiz->setOption (QWizard::DisabledBackButtonOnLastPage);
		const auto result = co_await UploadPending (CollectReport (*wiz), setStatus);
		if (page && page->isVisible ())
		{
			setStatus (MakeStatusMessage (result));
			page->wizard ()->setOption (QWizard::DisabledBackButtonOnLastPage, result.IssueCreationResult_.IsRight ());
		}
		else
			NotifyResult (result);
	}

	void FinalPage::on_Status__linkActivated (const QString& linkStr)
	{
		const auto& e = Util::MakeEntity (QUrl (linkStr),
					QString (),
					OnlyHandle | FromUserInitiated);
		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}
}
}
