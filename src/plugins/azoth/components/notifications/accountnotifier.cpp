/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "accountnotifier.h"
#include <QMainWindow>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/util.h>
#include <util/xpc/an/entityfields.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/irootwindowsmanager.h>
#include "util/azoth/anconstants.h"
#include "interfaces/azoth/iaccount.h"
#include "components/dialogs/joinconferencedialog.h"
#include "components/managers/accountsmanager.h"
#include "xmlsettingsmanager.h"
#include "util.h"

namespace LC::Azoth::Notifications
{
	AccountNotifier::AccountNotifier (const AccountsManager& accounts, QObject *parent)
	: QObject { parent }
	{
		accounts.OnEachAccount (*this,
				[this] (IAccount& acc)
				{
					auto& emitter = acc.GetAccountEmitter ();
					connect (&emitter,
							qOverload<const QString&, const QString&> (&Emitters::Account::itemUnsubscribed),
							this,
							&AccountNotifier::NotifyNonRosterUnsub);
					connect (&emitter,
							&Emitters::Account::mucInvitationReceived,
							this,
							std::bind_front (&AccountNotifier::HandleMUCInvitation, this, std::ref (acc)));
				});
	}

	void AccountNotifier::NotifyNonRosterUnsub (const QString& entryId, const QString& msg)
	{
		if (!XmlSettingsManager::Instance ().property ("NotifyAboutNonrosterUnsub").toBool ())
			return;

		const auto& name = Util::Name (entryId);
		const auto& str = msg.isEmpty () ?
				Util::PlainTextString { tr ("%1 unsubscribed from us.") }.Arg (name) :
				Util::PlainTextString { tr ("%1 unsubscribed from us: %2.") }.Arg (name, Util::PlainTextString { msg });
		GetProxyHolder ()->GetEntityManager ()->HandleEntity (Util::MakeNotification (EventTitle, str, Priority::Info));
	}

	void AccountNotifier::HandleMUCInvitation (IAccount& acc, const QVariantMap& ident, const QString& inviter, const QString& reason)
	{
		const auto& name = ident ["HumanReadableName"].toString ();

		const auto& fmtName = Util::Name (name);
		const auto& fmtInviter = Util::Name (inviter);
		const auto str = reason.isEmpty () ?
				Util::PlainTextString { tr ("You have been invited to %1 by %2.") }.Arg (fmtName, fmtInviter) :
				Util::PlainTextString { tr ("You have been invited to %1 by %2: %3") }.Arg (fmtName, fmtInviter, Util::PlainTextString { reason });

		auto e = Util::MakeNotification (EventTitle, str, Priority::Info);
		e.Additional_ [AN::EF::SenderID] = "org.LeechCraft.Azoth";
		e.Additional_ [AN::EF::EventCategory] = AN::CatIM;
		e.Additional_ [AN::EF::VisualPath] = QStringList (name);
		e.Additional_ [AN::EF::EventID] = "org.LC.Plugins.Azoth.Invited/" + name + '/' + inviter;
		e.Additional_ [AN::EF::EventType] = AN::TypeIMMUCInvite;
		e.Additional_ [AN::EF::Count] = 1;
		e.Additional_ [Fields::Msg] = reason;

		const auto& cancel = Util::MakeANCancel (e);

		const auto nh = new Util::NotificationActionHandler { e };
		nh->AddFunction (tr ("Join"),
				[&acc, ident, cancel]
				{
					const auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
					const auto dia = new JoinConferenceDialog { { &acc }, rootWM->GetPreferredWindow () };
					dia->SetJoinSource ({ acc, ident });
					dia->show ();

					GetProxyHolder ()->GetEntityManager ()->HandleEntity (cancel);
				});
		nh->AddDependentObject (acc.GetQObject ());

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}
}
