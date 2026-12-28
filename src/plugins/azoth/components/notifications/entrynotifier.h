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
#include <util/compat/functional.h>
#include <interfaces/core/ihookproxy.h>
#include "interfaces/azoth/azothcommon.h"
#include "types.h"

namespace LC::AN
{
	struct FieldData;
}

class IEntityManager;

namespace Media
{
	struct AudioInfo;
}

namespace LC::Azoth
{
	class IMessage;
	class ICLEntry;
	class IMUCEntry;

	class AvatarsManager;
	class ChatTabsManager;
	class EntriesManager;

	struct EntryStatus;
	struct IncomingMessageInfo;
	struct MoodInfo;
}

namespace LC::Azoth::Notifications
{
	class EntryNotifier : public QObject
	{
		Q_OBJECT

		IEntityManager& EntityMgr_;
		AvatarsManager * const AvatarsMgr_;
		const EntriesManager& EntriesMgr_;
		ChatTabsManager& TabsMgr_;
	public:
		static QList<AN::FieldData> GetANFields ();
		static QVariantMap SourceFields (const ICLEntry&);
		static QVariantMap RoomFields (const IMUCEntry&);

		EntryNotifier (AvatarsManager*, const EntriesManager&, ChatTabsManager&, QObject* = nullptr);

		void CreateChangesStateRule (const ICLEntry&);
		void CreateBecomesOnlineRule (const ICLEntry&);
		void CreateParticipantEnterRule (const IMUCEntry&, const Util::PlainTextString& nick);

		template<KnownEvent Event>
		void Cancel (const ICLEntry& conversation);

		void CancelAll (quint64 conversationStableId);

		void Notify (ICLEntry& conversation, const IncomingMessage& event);
		void Notify (ICLEntry& conversation, const AuthRequest& event);
		void Notify (ICLEntry& conversation, const TheirSubscription& event);
		void Notify (ICLEntry& conversation, const OurSubscription& event);
		void Notify (ICLEntry& conversation, const AttentionRequest& event);
		void Notify (ICLEntry& conversation, const StatusChange& event);
		void Notify (ICLEntry& conversation, const PepChange<ActivityInfo>& event);
		void Notify (ICLEntry& conversation, const PepChange<LocationInfo>& event);
		void Notify (ICLEntry& conversation, const PepChange<MoodInfo>& event);
		void Notify (ICLEntry& conversation, const PepChange<Media::AudioInfo>& event);
		void Notify (ICLEntry& conversation, const Typing& event);
	private:
		struct EntryEvent;
		struct MessageData;
		struct PreparedData;

		template<typename T>
		void NotifyPep (ICLEntry&, const PepChange<T>&, const Util::PlainTextString&, std::invocable<const T&> auto);

		template<KnownEvent Event>
		void SendNotification (const Event&, const EntryEvent& n, const MessageData&);

		template<KnownEvent Event>
		void SendNotification (const Event&, const EntryEvent& n, const PreparedData&);
	signals:
		void hookGotAuthRequest (LC::IHookProxy_ptr proxy,
				QObject *entry,
				QString msg);
	};
}
