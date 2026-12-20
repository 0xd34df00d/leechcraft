/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "selfcontact.h"
#include <algorithm>
#include <QXmppVCardManager.h>
#include "clientconnection.h"
#include "vcarddialog.h"
#include "accountsettingsholder.h"
#include "glooxmessage.h"

namespace LC
{
namespace Azoth
{
namespace Xoox
{
	SelfContact::SelfContact (const QString& fullJid, GlooxAccount *acc)
	: EntryBase (acc)
	{
		UpdateJid (fullJid);

		connect (this,
				&EntryBase::avatarChanged,
				this,
				[this] { Account_->UpdateOurPhotoHash (GetVCardPhotoHash ()); });
	}

	ICLEntry::Features SelfContact::GetEntryFeatures () const
	{
		return FPermanentEntry | FSelfContact;
	}

	ICLEntry::EntryType SelfContact::GetEntryType () const
	{
		return EntryType::Chat;
	}

	Util::PlainTextString SelfContact::GetEntryName () const
	{
		return Util::PlainTextString { Account_->GetNick () };
	}

	void SelfContact::SetEntryName (const QString&)
	{
		qWarning () << Q_FUNC_INFO
				<< "can't set name of self contact";
	}

	std::optional<EntryPersistentId> SelfContact::GetPersistentId () const
	{
		return EntryPersistentId::FromString ("self");
	}

	EntryConventionalId SelfContact::GetConventionalId () const
	{
		return EntryConventionalId::FromString (BareJid_);
	}

	QStringList SelfContact::Groups () const
	{
		return QStringList (tr ("Self contact"));
	}

	void SelfContact::SetGroups (const QStringList&)
	{
		qWarning () << Q_FUNC_INFO
				<< "can't set groups of self contact";
	}

	QStringList SelfContact::Variants () const
	{
		auto result = Status2Prio_.keys ();
		std::sort (result.begin (), result.end (),
				[this] (const QString& left, const QString& right)
					{ return Status2Prio_ [left] > Status2Prio_ [right]; });
		return result;
	}

	EntryStatus SelfContact::GetStatus (const QString& resource) const
	{
		if (resource == Resource_)
			return Account_->GetState ();

		return EntryBase::GetStatus (resource);
	}

	void SelfContact::SendMessage (const OutgoingMessage& message)
	{
		const auto msg = new GlooxMessage (message, GetJid (), Account_->GetClientConnection ().get ());
		AllMessages_ << msg;
		Account_->SendMessage (*msg);
		emit Emitter_.gotMessage (msg);
	}

	QList<QAction*> SelfContact::GetActions () const
	{
		return EntryBase::GetActions ();
	}

	void SelfContact::HandlePresence (const QXmppPresence& pres, const QString& resource)
	{
		EntryBase::HandlePresence (pres, resource);

		if (pres.type () == QXmppPresence::Available)
			UpdatePriority (resource, pres.priority ());
		else
			RemoveVariant (resource, Account_->GetClientConnection ()->GetOurResource () == resource);
	}

	void SelfContact::UpdatePriority (const QString& resource, int prio)
	{
		Status2Prio_ [resource] = prio;
		emit Emitter_.availableVariantsChanged (Variants ());
	}

	void SelfContact::RemoveVariant (const QString& resource, bool thisInstance)
	{
		if (thisInstance)
			for (const auto& otherResource : Status2Prio_.keys ())
				if (otherResource != resource)
					RemoveVariant (otherResource, false);

		Status2Prio_.remove (resource);
		Variants_.remove (resource);

		EntryBase::SetStatus (EntryStatus (SOffline, {}),
				resource,
				QXmppPresence (QXmppPresence::Unavailable));
	}

	QString SelfContact::GetJid () const
	{
		return BareJid_;
	}

	void SelfContact::UpdateJid (const QString& fullJid)
	{
		std::optional<GlobalConventionalId> oldId;
		if (!BareJid_.isEmpty ())
			oldId = GetGlobalConventionalId ();

		std::tie (BareJid_, Resource_) = ClientConnection::Split (fullJid);

		if (const auto& newId = GetGlobalConventionalId ();
			oldId && *oldId != newId)
			emit Account_->GetAccountEmitter ().conventionalIdChanged (*oldId, newId, *this);

		emit Emitter_.availableVariantsChanged (Variants ());
	}
}
}
}
