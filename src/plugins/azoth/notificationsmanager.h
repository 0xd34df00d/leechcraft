/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QVariantMap>
#include <interfaces/core/ihookproxy.h>
#include "interfaces/azoth/azothcommon.h"
#include "components/notifications/types.h"

namespace LC::AN
{
	struct FieldData;
}

class IEntityManager;

namespace Media
{
	struct AudioInfo;
}

namespace LC
{
namespace Azoth
{
	class IMessage;
	class ICLEntry;
	class IMUCEntry;
	class IAccount;

	class AccountsManager;
	class AvatarsManager;
	class ChatTabsManager;
	class EntriesManager;

	struct ActivityInfo;
	struct EntryStatus;
	struct IncomingMessageInfo;
	struct MoodInfo;

	class NotificationsManager : public QObject
	{
		Q_OBJECT

		IEntityManager& EntityMgr_;
		AvatarsManager * const AvatarsMgr_;
		const EntriesManager& EntriesMgr_;
		ChatTabsManager& TabsMgr_;

		QHash<IAccount*, QDateTime> LastAccountStatusChange_;
	public:
		static QList<AN::FieldData> GetANFields ();
		static QVariantMap SourceFields (const ICLEntry&);
		static QVariantMap RoomFields (const IMUCEntry&);

		NotificationsManager (AvatarsManager*, const AccountsManager&, const EntriesManager&, ChatTabsManager&, QObject* = nullptr);

		void AddCLEntry (QObject*);

		void CreateChangesStateRule (const ICLEntry&);
		void CreateBecomesOnlineRule (const ICLEntry&);
		void CreateParticipantEnterRule (const IMUCEntry&, const Util::PlainTextString& nick);

		template<Notifications::KnownEvent Event>
		void Cancel (const ICLEntry& conversation);

		void CancelAll (quint64 conversationStableId);

		void Notify (ICLEntry& conversation, const Notifications::IncomingMessage& event);
		void Notify (ICLEntry& conversation, const Notifications::AuthRequest& event);
		void Notify (ICLEntry& conversation, const Notifications::TheirSubscription& event);
		void Notify (ICLEntry& conversation, const Notifications::OurSubscription& event);
		void Notify (ICLEntry& conversation, const Notifications::AttentionRequest& event);
		void Notify (ICLEntry& conversation, const Notifications::LocationChange& event);
		void Notify (ICLEntry& conversation, const Notifications::Typing& event);
	private:
		void AddAccount (IAccount&);

		struct EntryEvent;
		struct MessageData;
		struct PreparedData;

		template<Notifications::KnownEvent Event>
		void SendNotification (const Event&, const EntryEvent& n, const MessageData&);

		template<Notifications::KnownEvent Event>
		void SendNotification (const Event&, const EntryEvent& n, const PreparedData&);

		void HandleStatusChanged (ICLEntry*, const EntryStatus&, const QString&);
		void HandleTuneChanged (ICLEntry&, const Media::AudioInfo&);
		void HandleMoodChanged (ICLEntry&, const MoodInfo&);
		void HandleActivityChanged (ICLEntry&, const ActivityInfo&);
	signals:
		void hookGotAuthRequest (LC::IHookProxy_ptr proxy,
				QObject *entry,
				QString msg);
	};
}
}
