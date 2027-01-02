/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "transferjobmanager.h"
#include <QUrl>
#include <QDesktopServices>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <interfaces/ijobholder.h>
#include <util/xpc/an/constants.h>
#include <util/xpc/an/entityfields.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <util/gui/asyncdialogs.h>
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include <util/sll/visitor.h>
#include <util/threads/coro.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/progressmanager.h>
#include <util/xpc/util.h>
#include <util/util.h>
#include "interfaces/azoth/iclentry.h"
#include "interfaces/azoth/iaccount.h"
#include "util/azoth/emitters/transfermanager.h"
#include "util/azoth/util.h"
#include "components/dialogs/filesenddialog.h"
#include "components/managers/accountsmanager.h"
#include "components/util/misc.h"
#include "../../core.h"
#include "../../xmlsettingsmanager.h"
#include "../../avatarsmanager.h"

namespace LC
{
namespace Azoth
{
	using Transfers::JobContext;
	using Transfers::DeofferReason;

	TransferJobManager::TransferJobManager (AvatarsManager *am, const AccountsManager& accounts, QObject *parent)
	: QObject { parent }
	, AvatarsMgr_ { am }
	{
		accounts.OnEachAccount (*this,
				[this] (IAccount& account)
				{
					if (const auto xferMgr = account.GetTransferManager ())
						AddAccountManager (account, *xferMgr);
				});
	}

	void TransferJobManager::AddAccountManager (IAccount& account, QObject& mgrObj)
	{
		auto& mgr = qobject_ref_cast<ITransferManager> (mgrObj);

		connect (&mgrObj,
				&QObject::destroyed,
				this,
				[this, &mgr]
				{
					for (auto& entryIncomingOffers : Entry2Incoming_)
					{
						const auto it = std::ranges::partition (entryIncomingOffers,
								[&mgr] (const IncomingOffer& offer) { return offer.Manager_ != &mgr; });
						for (const auto& offer : it)
							NotifyDeoffer (offer, DeofferReason::Expired);
						entryIncomingOffers.erase (it.begin (), it.end ());
					}
				});

		const auto& emitter = mgr.GetTransferManagerEmitter ();
		connect (&emitter,
				&Emitters::TransferManager::fileOffered,
				this,
				&TransferJobManager::HandleFileOffered);
		connect (&emitter,
				&Emitters::TransferManager::offerRevoked,
				this,
				[this, &mgr] (uint64_t jobId)
				{
					for (auto& offers : Entry2Incoming_)
					{
						const auto pos = std::ranges::find_if (offers,
								[&] (const IncomingOffer& offer) { return offer.JobId_ == jobId && offer.Manager_ == &mgr; });
						if (pos != offers.end ())
						{
							NotifyDeoffer (*pos, DeofferReason::Revoked);
							offers.erase (pos);
							return;
						}
					}

					qWarning () << "offerRevoked for unknown job" << jobId << dynamic_cast<QObject*> (&mgr);
				});

		connect (&account.GetAccountEmitter (),
				&Emitters::Account::removedCLItems,
				this,
				[this] (const QList<ICLEntry*>& entries)
				{
					for (const auto entry : entries)
						for (const auto& offer : Entry2Incoming_.take (entry))
						{
							if (offer.Manager_)
								offer.Manager_->Decline (offer);
							NotifyDeoffer (offer, DeofferReason::Expired);
						}
				});
	}

	QList<IncomingOffer> TransferJobManager::GetIncomingOffers (const ICLEntry& entry)
	{
		return Entry2Incoming_.value (&entry);
	}

	QString TransferJobManager::GenerateTransferEventId (const OutgoingFileOffer& offer)
	{
		const auto accountId = offer.Entry_.GetParentAccount ()->GetAccountId ();
		return "org.LC.Plugins.Azoth.OutgoingTransferTo/"_qs + accountId.ToString () + '/' + QString::number (OutgoingJobId_++);
	}

	void TransferJobManager::HandleJob (ITransferJob *job, const JobContext& context)
	{
		emit jobInitialized (*job, context);

		connect (&job->GetTransferJobEmitter (),
				&Emitters::TransferJob::stateChanged,
				this,
				[this, context] (const TransferState& state) { HandleStateChanged (state, context); });
	}

	namespace
	{
		Util::Task<QString> GetDefaultPath ()
		{
			auto path = XmlSettingsManager::Instance ().property ("DefaultXferSavePath").toString ();
			if (const QFileInfo pathInfo { path };
				!pathInfo.exists () && !QDir {}.mkpath (path))
			{
				qWarning () << "unable to create" << path;
				co_return {};
			}

			if (const QFileInfo pathInfo { path };
				pathInfo.exists () && pathInfo.isDir () && pathInfo.isWritable ())
				co_return path;

			const Util::PlainTextString question { TransferJobManager::tr ("Default path for incoming files "
						"doesn't exist, is not a directory or is unwritable. "
						"Would you like to change the path now? Refusing will abort the transfer.") };
			const auto answer = co_await Util::Dialogs::ShowMessageBox (QMessageBox::Warning,
					nullptr,
					"Azoth",
					question,
					QMessageBox::Yes | QMessageBox::No);
			if (answer != QMessageBox::Yes)
				co_return {};

			path = co_await Util::Dialogs::GetExistingDirectory ({
						.Caption_ = TransferJobManager::tr ("Select default path for incoming files"),
						.Dir_ = path,
					});
			if (!path.isEmpty ())
				XmlSettingsManager::Instance ().setProperty ("DefaultXferSavePath", path);

			co_return path;
		}

		Util::Task<QString> GetSavePath (QString dirPath, QString filename)
		{
			if (dirPath.isEmpty ())
				co_return {};

			if (const QDir dir { dirPath };
				!dir.exists (filename))
				co_return dir.filePath (filename);

			co_return co_await Util::Dialogs::GetSaveFileName ({
						.Caption_ = TransferJobManager::tr ("Select save path"),
						.Dir_ = dirPath,
					});
		}

		QString GetTransferEventId (const IncomingOffer& offer)
		{
			const auto accountId = offer.Entry_->GetParentAccount ()->GetAccountId ();
			return "org.LC.Plugins.Azoth.IncomingFileFrom/"_qs + accountId.ToString () + '/' + QString::number (offer.JobId_);
		}
	}

	Util::ContextTask<void> TransferJobManager::AcceptOffer (IncomingOffer offer, QString savePath)
	{
		co_await Util::AddContext { CoroContext_ };

		if (savePath.isEmpty () && IsPending (offer))
		{
			const auto& dirPath = co_await GetDefaultPath ();
			savePath = co_await GetSavePath (dirPath, offer.Name_);
			if (savePath.isEmpty ())
			{
				DeclineOffer (offer);
				co_return;
			}
		}

		if (!IsPending (offer))
		{
			const auto& text = offer.Entry_ ?
					tr ("Unable to accept %1: it is no longer offered.") :
					tr ("Unable to accept %1: the contact is no longer available.");
			const auto& e = Util::MakeNotification ("Azoth",
					Util::PlainTextString { text }.Arg (Util::Name (offer.Name_)),
					Priority::Critical);
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
			co_return;
		}

		if (const auto job = offer.Manager_->Accept (offer, savePath))
			HandleJob (job,
					{
						.Dir_ = JobContext::In { savePath },
						.OrigFilename_ = offer.Name_,
						.Size_ = offer.Size_,
						.EntryName_ = offer.Entry_->GetEntryName (),
						.EventId_ = GetTransferEventId (offer),
					});
		else
		{
			qWarning () << "unable to accept job";
			const auto& e = Util::MakeNotification ("Azoth",
					Util::PlainTextString { tr ("Unable to accept %1.") }.Arg (Util::Name (offer.Name_)),
					Priority::Critical);
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
		}

		Deoffer (offer, DeofferReason::Accepted);
	}

	void TransferJobManager::DeclineOffer (IncomingOffer offer)
	{
		if (!IsPending (offer))
			return;

		offer.Manager_->Decline (offer);
		Deoffer (offer, DeofferReason::Declined);
	}

	bool TransferJobManager::SendFile (const OutgoingFileOffer& offer)
	{
		const auto acc = offer.Entry_.GetParentAccount ();
		const auto mgr = qobject_cast<ITransferManager*> (acc->GetTransferManager ());
		if (!mgr)
		{
			qWarning () << offer.Entry_.GetGlobalStrongestId () << "does not support transfers";
			return false;
		}

		const auto job = mgr->SendFile (offer.Entry_, offer.Variant_, offer.FilePath_, offer.Comment_);
		if (!job)
		{
			qWarning () << offer.Entry_.GetGlobalStrongestId () << "unable to create job";
			return false;
		}

		const QFileInfo info { offer.FilePath_ };
		HandleJob (job,
				{
					.Dir_ = JobContext::Out {},
					.OrigFilename_ = info.fileName (),
					.Size_ = info.size (),
					.EntryName_ = offer.Entry_.GetEntryName (),
					.EventId_ = GenerateTransferEventId (offer),
				});
		return true;
	}

	bool TransferJobManager::IsPending (const IncomingOffer& offer) const
	{
		return offer.Entry_ && Entry2Incoming_.value (&*offer.Entry_).contains (offer);
	}

	void TransferJobManager::Deoffer (const IncomingOffer& offer, DeofferReason reason)
	{
		if (Entry2Incoming_ [offer.Entry_.UnsafeGet ()].removeOne (offer))
			NotifyDeoffer (offer, reason);
	}

	void TransferJobManager::NotifyDeoffer (const IncomingOffer& offer, DeofferReason reason)
	{
		emit jobDeoffered (offer, reason);

		if (offer.Entry_)
		{
			const auto& e = Util::MakeANCancel ("org.LeechCraft.Azoth", GetTransferEventId (offer));
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);

			Core::Instance ().IncreaseUnreadCount (&*offer.Entry_, -1);
			Core::Instance ().CheckFileIcon (*offer.Entry_);
		}
	}

	void TransferJobManager::HandleIncomingFinished (const JobContext& context, const JobContext::In& inInfo)
	{
		const auto& fileUrl = QUrl::fromLocalFile (inInfo.SavePath_);
		const auto& openEntity = Util::MakeEntity (fileUrl,
				{},
				IsDownloaded | FromUserInitiated | OnlyHandle);
		auto opener = [openEntity] { GetProxyHolder ()->GetEntityManager ()->HandleEntity (openEntity); };
		if (XmlSettingsManager::Instance ().property ("AutoOpenIncomingFiles").toBool ())
			opener ();

		auto e = Util::MakeAN ("Azoth",
				Util::PlainTextString { tr ("Received file from %1: %2.") }
					.Arg (Util::Name (context.EntryName_), Util::Name (QFileInfo { inInfo.SavePath_ }.fileName ())),
				Priority::Info,
				"org.LeechCraft.Azoth",
				AN::CatDownloads,
				AN::TypeDownloadFinished,
				Transfers::GetFinishedEventId (context));
		auto nh = new Util::NotificationActionHandler { e, this };
		nh->AddFunction (tr ("Open"), opener);
		nh->AddFunction (tr ("Open externally"), [fileUrl] { QDesktopServices::openUrl (fileUrl); });

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}

	void TransferJobManager::HandleFileOffered (const IncomingOffer& offer)
	{
		if (!offer.Entry_)
		{
			qWarning () << "offered file from dead entry";
			return;
		}

		emit jobOffered (offer);

		Entry2Incoming_ [&*offer.Entry_] << offer;

		const auto& name = Util::Name (offer.Name_);
		const Util::PlainTextString size { Util::MakePrettySize (offer.Size_) };
		const auto& sender = Util::Name (FormatNameWithAddress (*offer.Entry_));
		const auto& text = offer.Description_.isEmpty () ?
				Util::PlainTextString { tr ("File %1 (%2) offered from %3.") }.Arg (name, size, sender) :
				Util::PlainTextString { tr ("File %1 (%2) offered from %3: %4") }
					.Arg (name, size, sender, Util::PlainTextString { offer.Description_ });
		auto e = BuildNotification (Util::MakeNotification ("Azoth", text, Priority::Info),
				{ .Avatars_ = *AvatarsMgr_, .Conversation_ = *offer.Entry_ });
		e.Additional_ [AN::EF::EventType] = AN::TypeIMIncFile;
		e.Additional_ [AN::EF::EventID] = GetTransferEventId (offer);
		e.Additional_ [AN::EF::DeltaCount] = 1;

		auto nh = new Util::NotificationActionHandler { e };
		nh->AddFunction (tr ("Accept"), [this, offer] { AcceptOffer (offer, {}); });
		nh->AddFunction (tr ("Deny"), [this, offer] { DeclineOffer (offer); });
		nh->AddDependentObject (this);

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);

		Core::Instance ().IncreaseUnreadCount (&*offer.Entry_, 1);
		Core::Instance ().CheckFileIcon (*offer.Entry_);
	}

	namespace
	{
		QString XferError2Str (Transfers::ErrorReason error)
		{
			using enum Transfers::ErrorReason;
			switch (error)
			{
			case Aborted:
				return TransferJobManager::tr ("Transfer aborted.");
			case FileInaccessible:
				return TransferJobManager::tr ("Error accessing file.");
			case FileCorrupted:
				return TransferJobManager::tr ("File is corrupted.");
			case ProtocolError:
				return TransferJobManager::tr ("Protocol error.");
			}

			qWarning () << "unknown error" << static_cast<int> (error);
			return {};
		}

		QString GetErrorMessageTemplate (const JobContext& context)
		{
			return Util::Visit (context.Dir_,
					[] (JobContext::In) { return TransferJobManager::tr ("Unable to receive file from %1."); },
					[] (JobContext::Out) { return TransferJobManager::tr ("Unable to send file to %1."); });
		}

		QString GetNotificationMessageTemplate (Transfers::Phase phase)
		{
			using enum Transfers::Phase;
			switch (phase)
			{
			case Starting:
				return TransferJobManager::tr ("Transfer of %1 with %2 is being started...");
			case Transferring:
				return TransferJobManager::tr ("Transfer of %1 with %2 is started.");
			case Finished:
				return TransferJobManager::tr ("Transfer of %1 with %2 has finished.");
			}

			qWarning () << "unhandled state" << static_cast<int> (phase);
			return {};
		}
	}

	void TransferJobManager::HandleStateChanged (const TransferState& state, const JobContext& context)
	{
		Util::Visit (state,
				[&] (Transfers::Phase phase)
				{
					if (const auto in = std::get_if<JobContext::In> (&context.Dir_);
						in && phase == Transfers::Phase::Finished)
						HandleIncomingFinished (context, *in);
					else
					{
						const auto& e = Util::MakeNotification ("Azoth",
								Util::PlainTextString { GetNotificationMessageTemplate (phase) }
									.Arg (Util::Name (GetFilename (context)), Util::Name (context.EntryName_)),
								Priority::Info);
						GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
					}
				},
				[&] (const Transfers::Error& error)
				{
					const auto& what = Util::PlainTextString { GetErrorMessageTemplate (context) }
							.Arg (Util::Name (context.EntryName_));
					auto details = XferError2Str (error.Reason_);
					if (!error.Message_.isEmpty ())
						details += ' ' + error.Message_;

					const auto& e = Util::MakeNotification ("Azoth",
							"%1 %2"_pts.Arg (what, Util::PlainTextString { details }),
							error.Reason_ == Transfers::ErrorReason::Aborted ?
									Priority::Warning :
									Priority::Critical);
					GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
				});
	}
}
}
