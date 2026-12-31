/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <source_location>
#include <QWidget>
#include <QPointer>
#include <QDateTime>
#include <util/sll/richtextstring.h>
#include <util/sll/util.h>
#include <util/threads/coro/corocontext.h>
#include <util/threads/coro/taskfwd.h>
#include <interfaces/core/ihookproxy.h>
#include <interfaces/ihavetabs.h>
#include <interfaces/idndtab.h>
#include <interfaces/ihaverecoverabletabs.h>
#include <interfaces/iwkfontssettable.h>
#include "interfaces/azoth/azothcommon.h"
#include "components/managers/messagesmanager.h"
#include "ui_chattab.h"

class QTextBrowser;

namespace LC::Azoth::DndUtil
{
	struct DndContext;
}

namespace LC
{
namespace Util
{
	class FindNotificationWE;
	class WkFontsWidget;
}

namespace Azoth
{
	struct EntryStatus;
	struct IncomingMessageInfo;

	class IAccount;
	class ICLEntry;
	class IMessage;
	class IMUCEntry;
	class ITransferManager;

	class AvatarsManager;
	class CoreMessage;
	class ChatTabPartStateManager;
	class MsgEditAutocompleter;
	class MsgFormatterWidget;

	class ChatTab : public QWidget
				  , public ITabWidget
				  , public IRecoverableTab
				  , public IDNDTab
				  , public IWkFontsSettable
	{
		Q_OBJECT
		Q_INTERFACES (ITabWidget IRecoverableTab IDNDTab IWkFontsSettable)

		static QObject *S_ParentMultiTabs_;
		static TabClassInfo S_ChatTabClass_;
		static TabClassInfo S_MUCTabClass_;

		AvatarsManager * const AvatarsManager_;
		const EntriesManager& Entries_;
		IAccount * const Account_;

		Ui::ChatTab Ui_;
		std::unique_ptr<QToolBar> TabToolbar_;
		QTextBrowser *MUCEventLog_;
		QAction *ToggleRichText_ = nullptr;
		QAction *Call_ = nullptr;

		std::optional<GlobalStrongestId> EntryId_;

		std::unique_ptr<ChatTabPartStateManager> PartStateManager_;

		QList<QString> MsgHistory_;

		QList<IMessage*> HistoryMessages_;
		QDateTime LastDateTime_;
		QList<CoreMessage*> CoreMessages_;

		QIcon TabIcon_;

		MsgFormatterWidget *MsgFormatter_ = nullptr;
		MsgEditAutocompleter *MsgEditAutocompleter_ = nullptr;

		QString LastLink_;

		Util::FindNotificationWE *ChatFinder_;

		QImage LastAvatar_;

		int CurrentHistoryPosition_ = -1;

		int NumUnreadMsgs_ = 0;
		int ScrollbackPos_ = 0;
		bool HadHighlight_ = false;

		const bool IsMUC_;
		bool SkipNextActivation_ = false;
	public:
		enum class InteractionState : std::uint8_t
		{
			None,
			Current,
			Active,
			Attended,
		};
		Q_ENUM (InteractionState)
	private:
		InteractionState InteractionState_ = InteractionState::None;
	public:
		static void SetParentMultiTabs (QObject*);
		static void SetChatTabClassInfo (const TabClassInfo&);
		static void SetMUCTabClassInfo (const TabClassInfo&);

		static const TabClassInfo& GetChatTabClassInfo ();
		static const TabClassInfo& GetMUCTabClassInfo ();

		ChatTab (const ICLEntry&,
				IAccount*,
				AvatarsManager*,
				const EntriesManager&,
				Util::WkFontsWidget*,
				QWebEngineProfile*,
				QWidget* = nullptr);
		~ChatTab ();

		void AddActionPane (QWidget&);

		/** Prepare (or update after it has been changed) the theme.
		 */
		void PrepareTheme ();

		/** Is called after the tab has been added to the tabwidget so
		 * that it could set its icon and various other stuff.
		 */
		void HasBeenAdded ();

		TabClassInfo GetTabClassInfo () const;
		QList<QAction*> GetTabBarContextMenuActions () const;
		QObject* ParentMultiTabs ();
		QToolBar* GetToolBar () const;
		void Remove ();
		void TabMadeCurrent ();
		void TabMadeActive ();
		void TabLostActive ();
		void TabLostCurrent ();

		void SkipNextActivation ();

		InteractionState GetInteractionState () const;

		void UserRequestedInteraction ();

		void HandleIncomingMessage (const IMessage&, const IncomingMessageInfo&);
		void HandleOutgoingChatMessage (const IMessage&);

		std::optional<TabSaveInfo> GetTabSaveInfo () const;

		void FillMimeData (QMimeData*);
		bool CouldHandleDrop (const QMimeData&) const;
		bool HandleDrop (const QMimeData&);

		QObject* GetQObject ();
		void SetFontFamily (FontFamily, const QFont&);
		void SetFontSize (FontSize type, int size);

		Util::ContextTask<void> ShowUsersList ();

		void HandleMUCParticipantsChanged ();

		void UpdateEntryId (const GlobalStrongestId& id);
		void DetachFromEntry ();

		std::optional<QString> GetSelectedVariant () const;

		QString ReformatTitle ();

		void ReinitEntry ();
		void HandleEntryRemoval ();

		void ResyncLogs ();

		bool eventFilter (QObject*, QEvent*);

		template<typename T>
		T* GetEntry () const;
	public slots:
		void prepareMessageText (const QString&);
		void appendMessageText (const QString&);
		void insertMessageText (const QString&);
		void selectVariant (const QString&);
		QTextEdit* getMsgEdit ();

		void clearChat ();
	private slots:
		void on_MUCEventsButton__toggled (bool);
		void handleSeparateMUCLog (bool initial = false);

		void handleChatWindowSearch (const QString&);

		void messageSend ();
		void on_SubjectButton__toggled (bool);
		void on_SubjChange__released ();
		void on_View__loadFinished (bool);
		void handleHistoryBack ();
		void handleRichTextToggled ();
		void handleQuoteSelection ();
		void handleOpenLastLink ();
#ifdef ENABLE_MEDIACALLS
		void handleCallRequested ();
		void handleCall (QObject*);
#endif
		void handleVariantsChanged (QStringList);
		void handleStatusChanged (const EntryStatus&, const QString&);
		void handleChatPartStateChanged (const ChatPartState&, const QString&);
		void handleViewLinkClicked (QUrl, bool);
		void handleHistoryUp ();
		void handleHistoryDown ();

		void handleGotLastMessages (QObject*, const QList<QObject*>&);

		void handleSendButtonVisible ();

		void handleAccountStyleChanged (IAccount*);
	private:
		void SetEnabled (bool);

		void SetInteractionState (InteractionState, std::source_location = std::source_location::current ());

		DndUtil::DndContext GetDndContext ();

		void InitInteractionFilter ();

		void BuildBasicActions ();
		void InitEntrySpecific ();

		void InitAvatar ();
		Util::ContextTask<void> RerequestAvatar ();
		void SetAvatar (QImage&&);

		void ReinitEntryTypeSpecific ();

		void InitExtraActions ();
		void AddManagedActions (bool first);

		void InitMsgEdit (const ICLEntry&);
		void RegisterSettings ();

		void RequestLogs (int);

		struct SentMessage { const IMessage& Msg_; };
		struct HistoricMessage
		{
			const IMessage& Msg_;
			bool IsUnread_;
		};
		struct IncomingMessage
		{
			const IMessage& Msg_;
			IncomingMessageInfo Info_;
		};
		using SomeMessage = std::variant<SentMessage, HistoricMessage, IncomingMessage>;

		void AppendMessage (const SomeMessage&);

		/** Updates the tab icon and other usages of state icon from the
		 * TabIcon_.
		 */
		void UpdateStateIcon ();

		/** Insert nickname into message edit field.
		 */
		void InsertNick (const Util::PlainTextString& nick);
	signals:
		void changeTabName (const QString&);
		void changeTabIcon (const QIcon&);
		void removeTab ();
		void raiseTab ();

		void needToClose ();

		void entryMadeCurrent (const GlobalStrongestId&);
		void entryMadeActive (const GlobalStrongestId&);
		void entryLostCurrent (const GlobalStrongestId&);

		void messageSent ();

		void tabRecoverDataChanged ();

		void composingTextChanged (const QString&);
		void currentVariantChanged (const QString&);

		// Hooks
		void hookChatTabCreated (LC::IHookProxy_ptr proxy,
				QObject *chatTab,
				QObject *entry,
				QWebEngineView *webView);
		void hookLinkClicked (LC::IHookProxy_ptr proxy,
				QObject *chatTab,
				const QUrl& linkUrl);
		void hookGonnaAppendMsg (LC::IHookProxy_ptr proxy,
				QObject *message);
		void hookThemeReloaded (LC::IHookProxy_ptr proxy,
				QObject *chatTab,
				QWebEngineView *view,
				QObject *entry);

	LC_CORO_CONTEXT
	};

	typedef QPointer<ChatTab> ChatTab_ptr;
}
}
