/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/threads/coro/taskfwd.h>
#include <util/threads/coro/corocontext.h>
#include <interfaces/azoth/iclentry.h>
#include <interfaces/azoth/imucentry.h>
#include "types.h"

namespace LC::Azoth::Sarin
{
	class GroupsManager;

	class GroupChatEntry
		: public QObject
		, public ICLEntry
		, public IMUCEntry
	{
		Q_OBJECT
		Q_INTERFACES (LC::Azoth::ICLEntry LC::Azoth::IMUCEntry)

		GroupsManager& Mgr_;

		const QString GroupId_;
		QString Nick_;

		const uint32_t GroupNum_;
	public:
		explicit GroupChatEntry (const QString& nick, uint32_t groupNum, const QString& groupId, GroupsManager& mgr);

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

		void SendMessage (const OutgoingMessage& message) override;
		QList<IMessage*> GetAllMessages () const override;
		void PurgeMessages (const QDateTime& before) override;

		void SetChatPartState (ChatPartState, const QString&) override;

		EntryStatus GetStatus (const QString&) const override;
		void ShowInfo () override;
		QList<QAction*> GetActions () const override;
		QMap<QString, QVariant> GetClientInfo (const QString&) const override;
		void MarkMsgsRead () override;
		void ChatTabClosed () override;

		const ICLEntry& AsCLEntry () const override;
		MUCFeatures GetMUCFeatures () const override;
		Util::PlainTextString GetMUCSubject () const override;
		void SetMUCSubject (const QString& subject) override;
		bool CanChangeSubject () const override;
		QList<ICLEntry*> GetParticipants () override;
		bool IsAutojoined () const override;
		void Join () override;
		void Leave (const QString& msg) override;
		QString GetNick () const override;
		void SetNick (const QString& nick) override;
		QString GetGroupName () const override;
		QString GetRealId (const ICLEntry& participant) const override;
		QVariantMap GetIdentifyingData () const override;
		InviteCheckResult_t CanInvite (const ICLEntry& entry) const override;
		void InviteToMUC (ICLEntry&, const QString&) override;

		void HandlePeerJoined (uint32_t peerId);
		void HandlePeerExited (uint32_t peerId, const GroupPeerExitedEvent&);
	private:
		Util::ContextTask<void> RunLeave (QString, int retry = 0);
		Util::ContextTask<void> RunSetNick (QString, int retry = 0);
		Util::ContextTask<void> RunInvite (Pubkey, Util::PlainTextString);

		LC_CORO_CONTEXT
	};
}
