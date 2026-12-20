/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011 Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <interfaces/azoth/iclentry.h>
#include <interfaces/azoth/imucentry.h>
#include <interfaces/azoth/imucperms.h>
#include <interfaces/azoth/iconfigurablemuc.h>
#include "localtypes.h"

namespace LC::Azoth::Acetamide
{
	class ChannelHandler;
	class ChannelPublicMessage;
	class ChannelParticipantEntry;

	class ChannelCLEntry : public QObject
						 , public ICLEntry
						 , public IMUCEntry
						 , public IMUCPerms
						 , public IConfigurableMUC

	{
		Q_OBJECT
		Q_INTERFACES (LC::Azoth::IMUCEntry
				LC::Azoth::ICLEntry
				LC::Azoth::IMUCPerms
				LC::Azoth::IConfigurableMUC)

		ChannelHandler * const ICH_;
		QList<IMessage*> AllMessages_;

		MUCPerms_t Perms_;
	public:
		explicit ChannelCLEntry (ChannelHandler*);
		~ChannelCLEntry () override;

		ChannelHandler* GetChannelHandler () const;

		QObject* GetQObject () override;
		IAccount* GetParentAccount () const override;
		Features GetEntryFeatures () const override;
		EntryType GetEntryType () const override;
		Util::PlainTextString GetEntryName () const override;
		void SetEntryName (const QString&) override;
		std::optional<EntryPersistentId> GetPersistentId () const override;
		EntryConventionalId GetConventionalId () const override;
		QStringList Groups () const override;
		void SetGroups (const QStringList&) override;
		QStringList Variants () const override;
		void SendMessage (const OutgoingMessage&) override;
		QList<IMessage*> GetAllMessages () const override;
		void PurgeMessages (const QDateTime&) override;
		void SetChatPartState (ChatPartState, const QString&) override;
		QList<QAction*> GetActions () const override;
		QMap<QString, QVariant> GetClientInfo (const QString&) const override;
		void MarkMsgsRead () override;
		void ChatTabClosed () override;

		QString GetRealId (const ICLEntry&) const override;

		EntryStatus GetStatus (const QString& variant = QString ()) const override;
		void ShowInfo () override;

		// IMUCEntry
		const ICLEntry& AsCLEntry () const override;
		MUCFeatures GetMUCFeatures () const override;
		Util::PlainTextString GetMUCSubject () const override;
		bool CanChangeSubject () const override;
		void SetMUCSubject (const QString&) override;
		QList<ICLEntry*> GetParticipants () override;
		bool IsAutojoined () const override;
		void Join () override;
		void Leave (const QString&) override;
		QString GetNick () const override;
		void SetNick (const QString&) override;
		QString GetGroupName () const override;
		QVariantMap GetIdentifyingData () const override;
		InviteCheckResult_t CanInvite (const ICLEntry&) const override;
		void InviteToMUC (ICLEntry&, const QString&) override;

		void HandleMessage (ChannelPublicMessage*);

		// IMUCPerms
		QByteArray GetAffName (const ICLEntry&) const override;
		MUCPerms_t GetPerms (const ICLEntry&) const override;
		std::pair<QByteArray, QByteArray> GetKickPerm () const override;
		std::pair<QByteArray, QByteArray> GetBanPerm () const override;
		void SetPerm (ICLEntry&, const QByteArray&, const QByteArray&, const QString&) override;
		MUCPerms_t GetPossiblePerms () const override;
		Util::PlainTextString GetUserString (const QByteArray&) const override;
		bool IsLessByPerm (const ICLEntry&, const ICLEntry&) const override;
		bool MayChangePerm (const ICLEntry&, const QByteArray&, const QByteArray&) const override;
		bool IsMultiPerm (const QByteArray&) const override;

		ChannelModes GetChannelModes () const;

		// IConfigurableMUC
		QWidget* GetConfigurationWidget () override;
		void AcceptConfiguration (QWidget*) override;

		void RequestBanList ();
		void RequestExceptList ();
		void RequestInviteList ();
		void SetBanListItem (const QString&, const QString&, const QDateTime&);
		void SetExceptListItem (const QString&, const QString&, const QDateTime&);
		void SetInviteListItem (const QString&, const QString&, const QDateTime&);
		void AddBanListItem (const QString&);
		void RemoveBanListItem (const QString&);
		void AddExceptListItem (const QString&);
		void RemoveExceptListItem (const QString&);
		void AddInviteListItem (const QString&);
		void RemoveInviteListItem (const QString&);
		void SetNewChannelModes (const ChannelModes&);
		QString Role2String (ChannelRole) const;
	signals:
		void gotBanListItem (const QString&,
				const QString&, const QDateTime&);
		void gotExceptListItem (const QString&,
				const QString&, const QDateTime&);
		void gotInviteListItem (const QString&,
				const QString&, const QDateTime&);
		void gotNewChannelModes (const ChannelModes&);
	};
}
