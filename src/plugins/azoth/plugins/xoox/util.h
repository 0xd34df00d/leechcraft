/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <memory>
#include <QString>
#include <QXmppMucIq.h>
#include <QXmppDiscoveryIq.h>
#include <util/sll/richtextstring.h>
#include <interfaces/azoth/azothcommon.h>

class QDomElement;
class QDialog;
class QWidget;
class QDataStream;

class QXmppMessage;
class QXmppDataForm;
class QXmppPresence;

class GlooxAccount;

QDataStream& operator<< (QDataStream&, const QXmppDiscoIdentity&);
QDataStream& operator>> (QDataStream&, QXmppDiscoIdentity&);

namespace LC
{
namespace Azoth
{
struct EntryStatus;

namespace Xoox
{
class EntryBase;
class CapsDatabase;

namespace XooxUtil
{
	extern const QString NsRegister;

	QString RoleToString (const QXmppMucItem::Role&);
	QString AffiliationToString (const QXmppMucItem::Affiliation&);

	struct StaticClientInfo
	{
		QString Id_;
		QString HumanReadableName_;

		bool IsEmpty () const
		{
			return Id_.isEmpty () || HumanReadableName_.isEmpty ();
		}
	};
	StaticClientInfo GetStaticClientInfo (const QString&);

	QDomElement XmppElem2DomElem (const QXmppElement&);
	QXmppElement Form2XmppElem (const QXmppDataForm&);

	std::unique_ptr<QDialog> MakeFormDialog (QWidget*);

	bool CheckUserFeature (EntryBase *entry,
			const QString& variant, const QString& feature, const CapsDatabase *capsDB);

	QXmppMessage Forwarded2Message (const QXmppElement& wrapper);

	EntryStatus PresenceToStatus (const QXmppPresence& pres);

	QXmppPresence StatusToPresence (State, const Util::PlainTextString&, int);

	QString GetBareJid (const QString& entryId, GlooxAccount *acc);
}
}
}
}
