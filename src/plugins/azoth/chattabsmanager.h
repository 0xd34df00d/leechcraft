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
#include "components/chat/chattab.h"
#include "components/chats/activeentrytracker.h"

class QWidget;
class QWebEngineProfile;

namespace LC
{
namespace Util
{
	class WkFontsWidget;
}

namespace Azoth
{
	class ICLEntry;

	class AvatarsManager;
	class EntriesManager;
	class MessagesManager;

	class ChatTabsManager : public QObject
	{
		Q_OBJECT

		AvatarsManager * const AvatarsManager_;
		Util::WkFontsWidget * const FontsWidget_;
		QWebEngineProfile * const Profile_;
		const EntriesManager& Entries_;

		QSet<QString> StyleParams_;
		QHash<GlobalStrongestId, ChatTab_ptr> Entry2Tab_;
		QSet<GlobalStrongestId> EverOpened_;

		ActiveEntryTracker ActiveEntryTracker_;
	public:
		struct RestoreChatInfo
		{
			GlobalStrongestId EntryId_;
			QString Variant_ {};
			QString MsgText_ {};
			DynPropertiesList_t Props_;
		};
	private:
		QHash<GlobalStrongestId, RestoreChatInfo> RestoreInfo_;
	public:
		struct Deps
		{
			AvatarsManager& Avatars_;
			const EntriesManager& Entries_;
			const MessagesManager& Messages_;
			Util::WkFontsWidget& FontsWidget_;
		};

		explicit ChatTabsManager (const Deps&, QObject* = nullptr);

		const ActiveEntryTracker& GetActiveEntryTracker () const;

		QWidget* OpenChat (const QModelIndex&);
		ChatTab* OpenChat (const ICLEntry&, bool fromUser);

		void CloseChat (const ICLEntry&, bool fromUser);

		bool IsAttendedChat (const ICLEntry*) const;
		bool IsCurrentChat (const GlobalStrongestId&) const;
		bool HasChatBeenOpened (const GlobalStrongestId&) const;
		ChatTab* GetChatTab (const GlobalStrongestId& entryId) const;

		void EnqueueRestoreInfos (const QList<RestoreChatInfo>&);

		std::optional<QString> GetSelectedVariant (ICLEntry*) const;
	private:
		void CloseChatTab (ChatTab*, bool fromUser);
		void MergeTabs (const GlobalStrongestId& oldId, const GlobalStrongestId& newId);
	private slots:
		void chatWindowStyleChanged ();
	signals:
		void entryMadeCurrent (const GlobalStrongestId&);
		void entryMadeActive (const GlobalStrongestId&);
		void entryLostCurrent (const GlobalStrongestId&);

		void tabsIdsAboutToChange (const GlobalStrongestId& oldId, const GlobalStrongestId& newId);
	};
}
}
