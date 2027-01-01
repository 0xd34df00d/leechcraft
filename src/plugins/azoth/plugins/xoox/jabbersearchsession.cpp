/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "jabbersearchsession.h"
#include <QDialog>
#include <QStandardItemModel>
#include <QMessageBox>
#include <QtDebug>
#include <util/gui/asyncdialogs.h>
#include <util/threads/coro.h>
#include "glooxaccount.h"
#include "clientconnection.h"
#include "clientconnectionextensionsmanager.h"
#include "legacyformbuilder.h"
#include "formbuilder.h"
#include "util.h"

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	JabberSearchSession::JabberSearchSession (GlooxAccount *acc)
	: QObject (acc)
	, Model_ (new QStandardItemModel (this))
	, SM_ (acc->GetClientConnection ()->Exts ().Get<JabberSearchManager> ())
	{
		connect (&SM_,
				SIGNAL (gotServerError (QXmppIq)),
				this,
				SLOT (handleGotError (QXmppIq)));
	}

	void JabberSearchSession::RestartSearch (QString server)
	{
		Model_->clear ();

		CurrentServer_ = server;

		connect (&SM_,
				&JabberSearchManager::gotSearchFields,
				this,
				&JabberSearchSession::HandleGotSearchFields,
				Qt::UniqueConnection);
		SM_.RequestSearchFields (server);
	}

	QAbstractItemModel* JabberSearchSession::GetRepresentationModel () const
	{
		return Model_;
	}

	void JabberSearchSession::handleGotItems (const QString& server,
			const QList<JabberSearchManager::Item>& items)
	{
		if (server != CurrentServer_)
			return;

		disconnect (&SM_,
				SIGNAL (gotItems (QString, QList<JabberSearchManager::Item>)),
				this,
				SLOT (handleGotItems (QString, QList<JabberSearchManager::Item>)));

		if (items.isEmpty ())
			return;

		const QStringList& keys = items.first ().Dictionary_.keys ();
		Model_->setHorizontalHeaderLabels (keys);

		for (const auto& item : items)
		{
			QList<QStandardItem*> row;

			for (const auto& key : keys)
				row << new QStandardItem (item.Dictionary_.value (key, tr ("(unknown)")));

			Model_->appendRow (row);
		}
	}

	Util::ContextTask<void> JabberSearchSession::HandleGotSearchFields (QString server, QXmppElement elem)
	{
		co_await Util::AddContext { CoroContext_ };

		if (server != CurrentServer_)
			co_return;

		disconnect (&SM_,
				&JabberSearchManager::gotSearchFields,
				this,
				&JabberSearchSession::HandleGotSearchFields);

		const QXmppElement& xForm = elem.firstChildElement ("x");
		if (!xForm.isNull ())
		{
			QXmppDataForm form;
			form.parse (XooxUtil::XmppElem2DomElem (xForm));
			if (form.isNull ())
			{
				qWarning () << "unable to parse the search form of" << server;

				const auto text = Util::PlainTextString { tr ("Server %1 sent an invalid search form.") }
						.Arg (Util::PlainTextString { server });
				// TODO ActionResultReporter once the whole search is a coro
				Util::Dialogs::ShowMessageBox (QMessageBox::Warning, nullptr, "Search error", text);
				co_return;
			}

			FormBuilder fb { form };
			const auto dia = XooxUtil::MakeFormDialog (fb.CreateForm ());
			if (co_await Util::Dialogs::Exec (*dia) != QDialog::Accepted)
				co_return;

			SM_.SubmitSearchRequest (server, fb.GetUpdatedForm (QXmppDataForm::Submit));
		}
		else
		{
			LegacyFormBuilder fb;
			const auto dia = XooxUtil::MakeFormDialog (fb.CreateForm (elem));
			if (co_await Util::Dialogs::Exec (*dia) != QDialog::Accepted)
				co_return;

			SM_.SubmitSearchRequest (server, fb.GetFilledChildren ());
		}

		connect (&SM_,
				SIGNAL (gotItems (QString, QList<JabberSearchManager::Item>)),
				this,
				SLOT (handleGotItems (QString, QList<JabberSearchManager::Item>)),
				Qt::UniqueConnection);
	}

	void JabberSearchSession::handleGotError (const QXmppIq& iq)
	{
		if (CurrentServer_ != iq.from ())
			return;

		QString conditionText;
		switch (iq.error ().condition ())
		{
		case QXmppStanza::Error::ServiceUnavailable:
			conditionText = tr ("search service unavailable");
			break;
		case QXmppStanza::Error::FeatureNotImplemented:
			conditionText = tr ("search feature not implemented");
			break;
		case QXmppStanza::Error::Forbidden:
			conditionText = tr ("search is forbidden");
			break;
		case QXmppStanza::Error::RegistrationRequired:
			conditionText = tr ("registration is required for performing search");
			break;
		case QXmppStanza::Error::NotAllowed:
			conditionText = tr ("search not allowed");
			break;
		case QXmppStanza::Error::NotAuthorized:
			conditionText = tr ("search not authorized");
			break;
		case QXmppStanza::Error::ResourceConstraint:
			conditionText = tr ("too much search requests");
			break;
		default:
			conditionText = tr ("unknown condition %1")
					.arg (iq.error ().condition ());
			break;
		}

		auto text = Util::PlainTextString { tr ("Error searching on server %1: %2.") }
				.Arg (Util::PlainTextString { CurrentServer_ }, Util::PlainTextString { conditionText });

		if (const auto& origText = iq.error ().text ();
			!origText.isEmpty ())
			text = text + ' ' + Util::PlainTextString { tr ("Original error text: %1.") }
					.Arg (Util::PlainTextString { origText });

		Util::Dialogs::ShowMessageBox (QMessageBox::Warning, nullptr, "Search error", text);
	}
}
}
}
