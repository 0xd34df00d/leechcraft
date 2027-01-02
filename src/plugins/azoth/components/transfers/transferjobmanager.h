/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QHash>
#include <QModelIndex>
#include <util/threads/coro/corocontext.h>
#include <util/threads/coro/taskfwd.h>
#include "interfaces/azoth/itransfermanager.h"
#include "types.h"

class QAbstractItemModel;
class QToolBar;
class QUrl;

namespace LC::Util
{
	class ProgressManager;
	class ProgressModelRow;
}

namespace LC
{
namespace Azoth
{
	class ICLEntry;

	class AccountsManager;
	class AvatarsManager;

	class TransferJobManager : public QObject
	{
		Q_OBJECT

		AvatarsManager * const AvatarsMgr_;
		QHash<const ICLEntry*, QList<IncomingOffer>> Entry2Incoming_;

		uint64_t OutgoingJobId_ = 0;
	public:
		explicit TransferJobManager (AvatarsManager*, const AccountsManager&, QObject* = nullptr);

		Util::ContextTask<void> AcceptOffer (IncomingOffer, QString savePath = {});
		void DeclineOffer (IncomingOffer);
		QList<IncomingOffer> GetIncomingOffers (const ICLEntry&);

		struct OutgoingFileOffer
		{
			ICLEntry& Entry_;
			QString Variant_;
			QString FilePath_;
			QString Comment_;
		};
		bool SendFile (const OutgoingFileOffer&);
	private:
		void AddAccountManager (IAccount&, QObject&);

		QString GenerateTransferEventId (const OutgoingFileOffer&);

		void HandleJob (ITransferJob*, const Transfers::JobContext&);

		bool IsPending (const IncomingOffer&) const;
		void Deoffer (const IncomingOffer&, Transfers::DeofferReason);
		void NotifyDeoffer (const IncomingOffer&, Transfers::DeofferReason);

		void HandleIncomingFinished (const Transfers::JobContext&, const Transfers::JobContext::In&);
		void HandleFileOffered (const IncomingOffer&);
		void HandleStateChanged (const TransferState&, const Transfers::JobContext&);
	signals:
		void jobOffered (const IncomingOffer&);
		void jobDeoffered (const IncomingOffer&, Transfers::DeofferReason);

		void jobInitialized (ITransferJob&, const Transfers::JobContext&);

	LC_CORO_CONTEXT
	};
}
}
