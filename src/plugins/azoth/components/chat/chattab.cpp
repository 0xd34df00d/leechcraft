/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "chattab.h"
#include <algorithm>
#include <cmath>
#include <QWebEngineSettings>
#include <QBuffer>
#include <QPalette>
#include <QApplication>
#include <QShortcut>
#include <QMenu>
#include <QFileDialog>
#include <QMessageBox>
#include <QKeyEvent>
#include <QTextBrowser>
#include <QMimeData>
#include <QToolBar>
#include <QUrlQuery>
#include <util/xpc/defaulthookproxy.h>
#include <util/xpc/util.h>
#include <util/xsd/wkfontswidget.h>
#include <util/shortcuts/shortcutmanager.h>
#include <util/gui/asyncdialogs.h>
#include <util/gui/geometry.h>
#include <util/gui/findnotificationwe.h>
#include <util/gui/fontsizescrollchanger.h>
#include <util/sll/lambdaeventfilter.h>
#include <util/sll/scopeguards.h>
#include <util/sll/visitor.h>
#include <util/sll/prelude.h>
#include <util/sll/qtutil.h>
#include <util/threads/coro.h>
#include <util/threads/futures.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ipluginsmanager.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/iiconthememanager.h>
#include "interfaces/azoth/iclentry.h"
#include "interfaces/azoth/imessage.h"
#include "interfaces/azoth/iaccount.h"
#include "interfaces/azoth/imucentry.h"
#include "interfaces/azoth/iconfigurablemuc.h"
#include "interfaces/azoth/ichatstyleresourcesource.h"
#include "interfaces/azoth/isupportmediacalls.h"
#include "interfaces/azoth/imediacall.h"
#include "interfaces/azoth/ihistoryplugin.h"
#include "interfaces/azoth/iprovidecommands.h"
#include "util/azoth/entryidops.h"
#include "util/azoth/util.h"
#include "components/dialogs/bookmarksmanagerdialog.h"
#include "components/dialogs/userslistwidget.h"
#include "components/managers/messagesmanager.h"
#include "components/util/dnd.h"
#include "components/util/entries.h"
#include "components/util/messages.h"
#include "components/util/misc.h"
#include "components/util/settings.h"
#include "callchatwidget.h"
#include "chateventsadapter.h"
#include "chattabpartstatemanager.h"
#include "filetransfersection.h"
#include "msgeditautocompleter.h"
#include "msgformatterwidget.h"
#include "textedit.h"
#include "unreadqueuemanager.h"
#include "../../core.h"
#include "../../chattabsmanager.h"
#include "../../xmlsettingsmanager.h"
#include "../../callmanager.h"
#include "../../actionsmanager.h"
#include "../../proxyobject.h"
#include "../../customchatstylemanager.h"
#include "../../coremessage.h"
#include "../../dummymsgmanager.h"
#include "../../corecommandsmanager.h"
#include "../../resourcesmanager.h"
#include "../../avatarsmanager.h"

namespace LC
{
namespace Azoth
{
	QObject *ChatTab::S_ParentMultiTabs_ = 0;
	TabClassInfo ChatTab::S_ChatTabClass_;
	TabClassInfo ChatTab::S_MUCTabClass_;

	void ChatTab::SetParentMultiTabs (QObject *obj)
	{
		S_ParentMultiTabs_ = obj;
	}

	void ChatTab::SetChatTabClassInfo (const TabClassInfo& tc)
	{
		S_ChatTabClass_ = tc;
	}

	void ChatTab::SetMUCTabClassInfo (const TabClassInfo& tc)
	{
		S_MUCTabClass_ = tc;
	}

	const TabClassInfo& ChatTab::GetChatTabClassInfo ()
	{
		return S_ChatTabClass_;
	}

	const TabClassInfo& ChatTab::GetMUCTabClassInfo ()
	{
		return S_MUCTabClass_;
	}

	ChatTab::ChatTab (const ICLEntry& entry,
			IAccount *account,
			AvatarsManager *am,
			const EntriesManager& entries,
			Util::WkFontsWidget *fontsWidget,
			QWebEngineProfile *profile,
			QWidget *parent)
	: QWidget (parent)
	, AvatarsManager_ (am)
	, Entries_ (entries)
	, Account_ (account)
	, TabToolbar_ (new QToolBar (tr ("Azoth chat window"), this))
	, MUCEventLog_ (new QTextBrowser ())
	, EntryId_ (entry.GetGlobalStrongestId ())
	, NumUnreadMsgs_ (Core::Instance ().GetUnreadCount (GetEntry<ICLEntry> ()))
	, IsMUC_ (entry.GetEntryType () == ICLEntry::EntryType::MUC)
	{
		if (!IsMUC_)
			PartStateManager_ = std::make_unique<ChatTabPartStateManager> (*this);

		Ui_.setupUi (this);
		Ui_.View_->InitializePage (profile, entries);

		Ui_.MsgEdit_->SetShortcutManager (*Core::Instance ().GetShortcutManager ());
		Ui_.MsgEdit_->ForceUpdateVisibleLines ();

		fontsWidget->RegisterSettable (this);

		Ui_.View_->setFocusProxy (Ui_.MsgEdit_);
		for (const auto child : Ui_.View_->findChildren<QWidget*> ())
			child->setFocusProxy (Ui_.MsgEdit_);

		InitInteractionFilter ();
		Ui_.View_->installEventFilter (Util::MakeLambdaEventFilter<QEvent::ChildAdded> ([this] (QChildEvent *e)
				{
					if (const auto w = qobject_cast<QWidget*> (e->child ()))
						w->setFocusProxy (Ui_.MsgEdit_);
					return false;
				},
				*this));

		const auto settings = Ui_.View_->settings ();
		Util::InstallFontSizeChanger (*Ui_.View_,
				Util::PixelBasedParams
				{
					.GetView_ = [settings] { return settings->fontSize (QWebEngineSettings::DefaultFontSize); },
					.SetView_ = [settings] (int newFontSize)
							{
								settings->setFontSize (QWebEngineSettings::DefaultFontSize, newFontSize);
								settings->setFontSize (QWebEngineSettings::DefaultFixedFontSize, newFontSize);
								settings->setFontSize (QWebEngineSettings::MinimumFontSize, newFontSize);
							},
					.SetDefault_ = [fontsWidget] (int newFontSize)
							{
								fontsWidget->SetSize (FontSize::DefaultFontSize, newFontSize);
								fontsWidget->SetSize (FontSize::DefaultFixedFontSize, newFontSize);
								fontsWidget->SetSize (FontSize::MinimumFontSize, newFontSize);
							},
				});

		Ui_.MsgEdit_->installEventFilter (Util::MakeLambdaEventFilter<QEvent::KeyRelease> ([this] (QKeyEvent *ev)
				{
					if (ev->matches (QKeySequence::Copy) &&
						!Ui_.View_->page ()->selectedText ().isEmpty ())
					{
						Ui_.View_->pageAction (QWebEnginePage::Copy)->trigger ();
						return true;
					}

					return false;
				},
				*this));

		MUCEventLog_->installEventFilter (this);

		Ui_.View_->SetDropHandler ({
					.CanDrop_ = [this] (const QMimeData& mime)
							{
								const auto entry = GetEntry<ICLEntry> ();
								return entry && DndUtil::CanHandleDroppedOnto (Entries_, mime, *entry);
							},
					.Drop_ = [this] (const QMimeData& mime)
							{
								return DndUtil::HandleDroppedOnto (mime, GetEntry<ICLEntry> (), GetDndContext ());
							},
				});
		Ui_.MsgEdit_->SetDropHandler ({
					.CanDrop_ = [this] (const QMimeData& mime)
							{
								return GetEntry<ICLEntry> () && DndUtil::CanDropAttachments (mime);
							},
					.Drop_ = [this] (const QMimeData& mime)
							{
								return DndUtil::DropAttachments (mime, GetEntry<ICLEntry> (), GetDndContext ());
							},
				});

		Ui_.SubjBox_->setVisible (false);
		Ui_.SubjChange_->setEnabled (false);

		Ui_.SendButton_->setIcon (Core::Instance ().GetProxy ()->
					GetIconThemeManager ()->GetIcon ("key-enter"));
		connect (Ui_.SendButton_,
				SIGNAL (released ()),
				this,
				SLOT (messageSend ()));

		ChatFinder_ = new Util::FindNotificationWE (Core::Instance ().GetProxy (), Ui_.View_);
		ChatFinder_->hide ();

		InitMsgEdit (entry);
		InitAvatar ();
		BuildBasicActions ();

		Core::Instance ().RegisterHookable (this);

		QSize ccSize = Ui_.CharCounter_->size ();
		ccSize.setWidth (fontMetrics ().horizontalAdvance (" 9999"));
		Ui_.CharCounter_->resize (ccSize);

		connect (Ui_.View_,
				SIGNAL (linkClicked (QUrl, bool)),
				this,
				SLOT (handleViewLinkClicked (QUrl, bool)));
		connect (Ui_.View_,
				SIGNAL (chatWindowSearchRequested (QString)),
				this,
				SLOT (handleChatWindowSearch (QString)));

		DummyMsgManager::Instance ().ClearMessages (GetEntry<QObject> ());
		PrepareTheme ();

		InitEntrySpecific ();
		ReinitEntry ();
		InitExtraActions ();
		RegisterSettings ();

		emit hookChatTabCreated (std::make_shared<Util::DefaultHookProxy> (),
				this,
				GetEntry<QObject> (),
				Ui_.View_);

		connect (Core::Instance ().GetCustomChatStyleManager (),
				SIGNAL (accountStyleChanged (IAccount*)),
				this,
				SLOT (handleAccountStyleChanged (IAccount*)));

		connect (Ui_.VariantBox_,
				&QComboBox::currentTextChanged,
				this,
				&ChatTab::currentVariantChanged);

		new FileTransferSection { *this, *Core::Instance ().GetTransferJobManager () };
	}

	ChatTab::~ChatTab ()
	{
		Ui_.View_->setFocusProxy (nullptr);

		if (auto entry = GetEntry<ICLEntry> ())
			entry->ChatTabClosed ();

		qDeleteAll (HistoryMessages_);
		qDeleteAll (CoreMessages_);
		DummyMsgManager::Instance ().ClearMessages (GetEntry<QObject> ());
		delete Ui_.MsgEdit_->document ();

		delete MUCEventLog_;
	}

	void ChatTab::AddActionPane (QWidget& pane)
	{
		const auto editIdx = Ui_.MainLayout_->indexOf (Ui_.MsgEditLayout_);
		const auto fmtIdx = Ui_.MainLayout_->indexOf (MsgFormatter_);
		Ui_.MainLayout_->insertWidget (std::min (editIdx, fmtIdx), &pane);
	}

	void ChatTab::PrepareTheme ()
	{
		const auto entry = GetEntry<QObject> ();
		auto data = Core::Instance ().GetSelectedChatTemplate (entry, Ui_.View_->page ());
		if (data.isEmpty ())
			data = QString (R"delim(
				<?xml version="1.0" encoding="utf-8"?>
				<!DOCTYPE html PUBLIC "-//W3C//DTD XHTML 1.0 Transitional//EN" "http://www.w3.org/TR/xhtml1/DTD/xhtml1-transitional.dtd">
				<html xmlns="http://www.w3.org/1999/xhtml">
					<head>
						<meta http-equiv="Content-Type" content="text/html; charset=utf-8" />
						<title></title>
					</head>
					<body>
						<h1 style="color:red">%1</h1>
					</body>
				</html>)delim")
					.arg (tr ("Unable to load style, please check you've enabled at least one styles plugin."));

		Ui_.View_->setContent (data.toUtf8 (),
				"text/html", //"application/xhtml+xml" fails to work, though better to use it
				Core::Instance ().GetSelectedChatTemplateURL (entry));
	}

	void ChatTab::HasBeenAdded ()
	{
		SkipNextActivation_ = false;
		UpdateStateIcon ();
	}

	TabClassInfo ChatTab::GetTabClassInfo () const
	{
		return IsMUC_ ? S_MUCTabClass_ : S_ChatTabClass_;
	}

	QList<QAction*> ChatTab::GetTabBarContextMenuActions () const
	{
		const auto mgr = Core::Instance ().GetActionsManager ();
		return Util::Filter (mgr->GetEntryActions (GetEntry<ICLEntry> ()),
				[mgr] (QAction *act)
				{
					return act->isSeparator () ||
							mgr->GetAreasForAction (act)
									.contains (ActionsManager::CLEAATabCtxtMenu);
				});
	}

	QObject* ChatTab::ParentMultiTabs ()
	{
		return S_ParentMultiTabs_;
	}

	QToolBar* ChatTab::GetToolBar () const
	{
		return TabToolbar_.get ();
	}

	void ChatTab::Remove ()
	{
		emit needToClose ();
	}

	void ChatTab::TabMadeCurrent ()
	{
		if (EntryId_)
			emit entryMadeCurrent (*EntryId_);

		SetInteractionState (InteractionState::Current);

		Ui_.MsgEdit_->setFocus ();
	}

	void ChatTab::TabMadeActive ()
	{
		if (EntryId_)
			emit entryMadeActive (*EntryId_);

		if (!std::exchange (SkipNextActivation_, false))
			SetInteractionState (InteractionState::Attended);
		else
			SetInteractionState (InteractionState::Active);
	}

	void ChatTab::TabLostActive ()
	{
		SetInteractionState (InteractionState::Current);
	}

	void ChatTab::TabLostCurrent ()
	{
		if (EntryId_)
			emit entryLostCurrent (*EntryId_);
		SetInteractionState (InteractionState::None);
	}

	void ChatTab::SkipNextActivation ()
	{
		SkipNextActivation_ = true;
	}

	ChatTab::InteractionState ChatTab::GetInteractionState () const
	{
		return InteractionState_;
	}

	void ChatTab::UserRequestedInteraction ()
	{
		if (InteractionState_ >= InteractionState::Active)
			SetInteractionState (InteractionState::Attended);
	}

	std::optional<TabSaveInfo> ChatTab::GetTabSaveInfo () const
	{
		const auto entry = GetEntry<ICLEntry> ();
		if (!entry)
			return {};

		TabSaveInfo info { .Name_ = tr ("Chat with %1.").arg (entry->GetEntryName ().UnsafeUnwrap ()), .Icon_ = QPixmap::fromImage (LastAvatar_) };

		QDataStream stream (&info.Data_, QIODevice::WriteOnly);
		const auto muc = entry->GetEntryType () == ICLEntry::EntryType::MUC ? GetEntry<IMUCEntry> () : nullptr;
		stream << (muc ? "muctab3"_qba : "chattab3"_qba);
		Serialize (stream, entry->GetGlobalStrongestId ());
		if (muc)
			stream << GetEntry<IMUCEntry> ()->GetIdentifyingData ();
		else
			stream << GetSelectedVariant ().value_or ({});
		stream << Ui_.MsgEdit_->toPlainText ();

		return info;
	}

	void ChatTab::FillMimeData (QMimeData *data)
	{
		if (const auto entry = GetEntry<ICLEntry> ())
			DndUtil::Encode ({ { entry, {} } }, *data);
	}

	bool ChatTab::CouldHandleDrop (const QMimeData& data) const
	{
		const auto entry = GetEntry<ICLEntry> ();
		if (DndUtil::HasContacts (&data))
			return entry && DndUtil::CanDropContacts (Entries_, data, *entry);

		return data.hasText () || (entry && DndUtil::CanDropAttachments (data));
	}

	bool ChatTab::HandleDrop (const QMimeData& data)
	{
		if (DndUtil::HandleDroppedOnto (data, GetEntry<ICLEntry> (), GetDndContext ()))
			return true;

		if (!data.hasText ())
			return false;

		appendMessageText (data.text ());
		return true;
	}

	QObject* ChatTab::GetQObject ()
	{
		return this;
	}

	void ChatTab::SetFontFamily (FontFamily family, const QFont& font)
	{
		Ui_.View_->settings ()->setFontFamily (static_cast<QWebEngineSettings::FontFamily> (family), font.family ());
	}

	void ChatTab::SetFontSize (FontSize type, int size)
	{
		Ui_.View_->settings ()->setFontSize (static_cast<QWebEngineSettings::FontSize> (type), size);
	}

	Util::ContextTask<void> ChatTab::ShowUsersList ()
	{
		IMUCEntry *muc = GetEntry<IMUCEntry> ();
		if (!muc)
			co_return;

		co_await Util::AddContext { CoroContext_ };

		const auto& parts = muc->GetParticipants ();
		UsersListWidget w (parts, [] (ICLEntry *entry) { return entry->GetEntryName (); }, this);
		if (co_await Util::Dialogs::Exec (w) != QDialog::Accepted)
			co_return;

		if (const auto part = w.GetActivatedParticipant ())
			InsertNick (part->GetEntryName ());
	}

	void ChatTab::HandleMUCParticipantsChanged ()
	{
		IMUCEntry *muc = GetEntry<IMUCEntry> ();
		if (!muc)
			return;

		const auto entry = GetEntry<ICLEntry> ();

		const int parts = muc->GetParticipants ().size ();
		auto text = FormatNameWithAddress (*entry).UnsafeUnwrap ();
		text += ' ' + tr ("[%n participant(s)]", nullptr, parts);
		Ui_.EntryInfo_->setText (text);
	}

	void ChatTab::SetEnabled (bool enabled)
	{
		auto children = findChildren<QWidget*> ();
		children += TabToolbar_.get ();
		children += MUCEventLog_;
		children += MsgFormatter_;
		for (auto child : children)
			if (child != Ui_.View_ && !child->window ()->isModal ())
				child->setEnabled (enabled);

		if (enabled)
			AddManagedActions (false);
	}

	void ChatTab::UpdateEntryId (const GlobalStrongestId& id)
	{
		if (EntryId_ == id)
			return;

		if (EntryId_ && EntryId_->GetKind () == IdKind::Persistent)
			qCritical () << "updating a persistent entry ID from" << *EntryId_ << "to" << id;

		EntryId_ = id;
		MsgEditAutocompleter_->UpdateEntryId (id);
		MsgFormatter_->UpdateEntryId (id);
	}

	void ChatTab::DetachFromEntry ()
	{
		if (!EntryId_)
			return;

		EntryId_.reset ();
		MsgEditAutocompleter_->UpdateEntryId ({});
		MsgFormatter_->UpdateEntryId ({});
	}

	std::optional<QString> ChatTab::GetSelectedVariant () const
	{
		if (const auto& text = Ui_.VariantBox_->currentText ();
			!text.isEmpty ())
			return text;
		return {};
	}

	bool ChatTab::eventFilter (QObject *obj, QEvent *event)
	{
		if (obj == MUCEventLog_ && event->type () == QEvent::Close)
			Ui_.MUCEventsButton_->setChecked (false);

		return false;
	}

	namespace
	{
		bool TextMatchesCmd (const QString& text, const QString& cmd)
		{
			if (text == cmd)
				return true;

			if (!text.startsWith (cmd))
				return false;

			return text [cmd.size ()].isSpace ();
		}

		/** Processes the outgoing messages, replacing /nick with calls
		 * to the entity to change nick, for example, etc.
		 *
		 * If this function returns true, processing (and sending) the
		 * message should be aborted.
		 *
		 * @return true if the processing should be aborted, false
		 * otherwise.
		 */
		bool ProcessOutgoingMsg (ICLEntry *entry, QString& text)
		{
			auto cmdProvs = Core::Instance ().GetProxy ()->
					GetPluginsManager ()->GetAllCastableTo<IProvideCommands*> ();
			cmdProvs << Core::Instance ().GetCoreCommandsManager ();
			for (const auto prov : cmdProvs)
				for (const auto& cmd : prov->GetStaticCommands (entry))
				{
					if (!std::any_of (cmd.Names_.begin (), cmd.Names_.end (),
							[&text] (const QString& name) { return TextMatchesCmd (text, name); }))
						continue;

					const auto entryObj = entry->GetQObject ();
					try
					{
						const auto handled = Util::Visit (cmd.Command_ (entry, text),
								[] (bool res) { return res; },
								[&text] (const TextMorphResult& result)
								{
									text = result.NewText_;
									return false;
								},
								[entryObj] (const StringCommandResult& result)
								{
									const auto msg = new CoreMessage
									{
										result.Message_,
										QDateTime::currentDateTime (),
										IMessage::Type::ServiceMessage,
										IMessage::Direction::In,
										entryObj,
										entryObj
									};
									msg->Store ();
									return result.StopProcessing_;
								});
						if (handled)
							return true;
					}
					catch (const CommandException& ex)
					{
						auto body = ChatTab::tr ("Cannot execute %1.")
								.arg ("<em>" + text + "</em>");
						body += " " + ex.GetError ();

						const auto msg = new CoreMessage
						{
							body,
							QDateTime::currentDateTime (),
							IMessage::Type::ServiceMessage,
							IMessage::Direction::In,
							entryObj,
							entryObj
						};
						msg->Store ();

						if (!ex.CanTryOtherCommands ())
							return true;
					}
				}

			return false;
		}
	}

	void ChatTab::messageSend ()
	{
		auto text = Ui_.MsgEdit_->toPlainText ();
		if (text.isEmpty ())
			return;

		bool clear = true;
		auto clearGuard = Util::MakeScopeGuard ([&clear, &text, this]
				{
					if (!clear)
						return;

					Ui_.MsgEdit_->clear ();
					CurrentHistoryPosition_ = -1;
					MsgHistory_.prepend (text);
				});

		const auto e = GetEntry<ICLEntry> ();
		if (ProcessOutgoingMsg (e, text))
			return;

		if (SendMessage (*e, { .Variant_ = GetSelectedVariant (), .Body_ = text, .RichTextBody_ = MsgFormatter_->GetRichText () }))
			emit messageSent ();
		else
			clear = false;
	}

	void ChatTab::on_SubjectButton__toggled (bool show)
	{
		Ui_.SubjBox_->setVisible (show);
		Ui_.SubjChange_->setEnabled (show);

		if (!show)
			return;

		IMUCEntry *me = GetEntry<IMUCEntry> ();
		if (!me)
			return;

		Ui_.SubjEdit_->setReadOnly (!me->CanChangeSubject ());
		Ui_.SubjEdit_->setPlainText (me->GetMUCSubject ().GetPlainText ());
	}

	void ChatTab::on_SubjChange__released ()
	{
		Ui_.SubjectButton_->setChecked (false);

		IMUCEntry *me = GetEntry<IMUCEntry> ();
		if (!me)
			return;

		me->SetMUCSubject (Ui_.SubjEdit_->toPlainText ());
	}

	void ChatTab::on_View__loadFinished (bool ok)
	{
		if (!ok)
			return;

		emit hookThemeReloaded (std::make_shared<Util::DefaultHookProxy> (),
				this, Ui_.View_, GetEntry<QObject> ());

		for (const auto msg : HistoryMessages_)
			AppendMessage (HistoricMessage { *msg, false });

		ICLEntry *e = GetEntry<ICLEntry> ();
		if (!e)
		{
			qWarning () << Q_FUNC_INFO
					<< "null entry";
			return;
		}

		auto messages = e->GetAllMessages ();

		const auto& dummyMsgs = DummyMsgManager::Instance ().GetIMessages (e->GetQObject ());
		if (!dummyMsgs.isEmpty ())
		{
			messages += dummyMsgs;
			std::sort (messages.begin (), messages.end (), Util::ComparingBy (&IMessage::GetDateTime));
		}

		for (const auto msg : messages)
			AppendMessage (HistoricMessage { *msg, !Core::Instance ().GetUnreadQueueManager ()->IsMessageRead (msg->GetQObject ()) });

		QFile scrollerJS (":/plugins/azoth/resources/scripts/scrollers.js");
		if (!scrollerJS.open (QIODevice::ReadOnly))
			qWarning () << Q_FUNC_INFO
					<< "unable to open script file"
					<< scrollerJS.errorString ();
		else
			Ui_.View_->page ()->runJavaScript (QString::fromUtf8 (scrollerJS.readAll ()));
	}

#ifdef ENABLE_MEDIACALLS
	void ChatTab::handleCallRequested ()
	{
		const auto& variant = Ui_.VariantBox_->currentText ();
		Core::Instance ().GetCallManager ()->Call (GetEntry<ICLEntry> (), variant);
	}

	void ChatTab::handleCall (QObject *callObj)
	{
		const auto call = qobject_cast<IMediaCall*> (callObj);
		if (!call)
		{
			qWarning () << Q_FUNC_INFO
					<< "null call object from"
					<< sender ();
			return;
		}

		if (call->GetEntry ().GetGlobalStrongestId () != EntryId_)
			return;

		CallChatWidget *widget = new CallChatWidget (callObj);
		const int idx = Ui_.MainLayout_->indexOf (Ui_.View_);
		Ui_.MainLayout_->insertWidget (idx, widget);
	}
#endif

	void ChatTab::clearChat ()
	{
		ICLEntry *entry = GetEntry<ICLEntry> ();
		if (!entry)
			return;

		ScrollbackPos_ = 0;

		const auto grace = XmlSettingsManager::Instance ()
				.property ("ChatClearGraceTime").toInt ();
		const auto& upTo = grace ? QDateTime::currentDateTime ().addSecs (-grace) : QDateTime {};
		entry->PurgeMessages (upTo);

		qDeleteAll (HistoryMessages_);
		HistoryMessages_.clear ();
		qDeleteAll (CoreMessages_);
		CoreMessages_.clear ();
		DummyMsgManager::Instance ().ClearMessages (GetEntry<QObject> ());
		LastDateTime_ = QDateTime ();
		PrepareTheme ();
	}

	void ChatTab::handleHistoryBack ()
	{
		ScrollbackPos_ += 50;
		ResyncLogs ();
	}

	void ChatTab::handleRichTextToggled ()
	{
		PrepareTheme ();
		if (EntryId_)
			UpdateWithDefaultValue (ToggleRichText_->isChecked (),
					*EntryId_, "RichTextStates", "ShowRichTextMessageBody");
	}

	void ChatTab::handleQuoteSelection ()
	{
		const QString& selected = Ui_.View_->selectedText ();
		if (selected.isEmpty ())
			return;

		auto split = selected.split ('\n');
		for (auto& item : split)
			item.prepend ("> ");
		split.push_back ({});

		const auto& toInsert = split.join ("\n");
		Ui_.MsgEdit_->textCursor ().insertText (toInsert);
	}

	void ChatTab::handleOpenLastLink ()
	{
		if (LastLink_.isEmpty ())
			return;

		const auto& e = Util::MakeEntity (QUrl (LastLink_), {}, FromUserInitiated | OnlyHandle);
		Core::Instance ().GetProxy ()->GetEntityManager ()->HandleEntity (e);
	}

	void ChatTab::HandleIncomingMessage (const IMessage& msg, const IncomingMessageInfo& info)
	{
		const auto entry = GetEntry<ICLEntry> ();

		const bool isAttended = InteractionState_ >= InteractionState::Attended;

		bool shouldReformat = false;
		if (info.IsUnread_)
		{
			++NumUnreadMsgs_;
			shouldReformat = true;
		}
		else if (isAttended)
			entry->MarkMsgsRead ();			// TODO can this be refactored and dropped?

		if (msg.GetMessageType () == IMessage::Type::MUCMessage &&
				!isAttended &&
				!HadHighlight_)
		{
			HadHighlight_ = info.IsHighlight_;
			if (HadHighlight_)
				shouldReformat = true;
		}

		if (shouldReformat)
			ReformatTitle ();

		const int idx = Ui_.VariantBox_->findText (msg.GetOtherVariant ());
		if (idx != -1)
			Ui_.VariantBox_->setCurrentIndex (idx);

		AppendMessage (IncomingMessage { msg, info });
	}

	void ChatTab::HandleOutgoingChatMessage (const IMessage& msg)
	{
		AppendMessage (SentMessage { msg });
	}

	void ChatTab::handleVariantsChanged (QStringList variants)
	{
		if (!variants.isEmpty () &&
				!variants.contains (QString ()))
			variants.prepend (QString ());

		if (variants.size () == Ui_.VariantBox_->count ())
		{
			bool samelist = true;
			for (int i = 0, size = variants.size (); i < size; ++i)
				if (variants.at (i) != Ui_.VariantBox_->itemText (i))
				{
					samelist = false;
					break;
				}

			if (samelist)
				return;
		}

		const auto guard = Util::BlockSignal (Ui_.VariantBox_,
				&QComboBox::currentTextChanged,
				this,
				&ChatTab::currentVariantChanged);

		const auto& previous = Ui_.VariantBox_->currentText ();
		Ui_.VariantBox_->clear ();

		for (const auto& variant : variants)
		{
			const State& st = GetEntry<ICLEntry> ()->GetStatus (variant).State_;
			const QIcon& icon = ResourcesManager::Instance ().GetIconForState (st);
			Ui_.VariantBox_->addItem (icon, variant);
		}

		if (!variants.isEmpty ())
		{
			const int pos = std::max (0, Ui_.VariantBox_->findText (previous));
			Ui_.VariantBox_->setCurrentIndex (pos);
		}

		Ui_.VariantBox_->setVisible (variants.size () > 1);

		if (const auto& current = Ui_.VariantBox_->currentText ();
			current != previous)
			emit currentVariantChanged (Ui_.VariantBox_->currentText ());

		if (variants.isEmpty ())
			handleStatusChanged (EntryStatus (), QString ());
	}

	void ChatTab::handleStatusChanged (const EntryStatus& status, const QString& variant)
	{
		auto entry = GetEntry<ICLEntry> ();
		if (entry->GetEntryType () == ICLEntry::EntryType::MUC)
			return;

		const QStringList& vars = entry->Variants ();
		handleVariantsChanged (vars);

		if (vars.value (0) == variant ||
				variant.isEmpty () ||
				vars.isEmpty ())
		{
			const QIcon& icon = ResourcesManager::Instance ().GetIconForState (status.State_);
			TabIcon_ = icon;
			UpdateStateIcon ();
		}
	}

	void ChatTab::handleChatPartStateChanged (const ChatPartState& state, const QString&)
	{
		auto entry = GetEntry<ICLEntry> ();
		auto text = FormatNameWithAddress (*entry).UnsafeUnwrap ();

		QString chatState;
		switch (state)
		{
		case CPSActive:
			chatState = tr ("participating");
			break;
		case CPSInactive:
			chatState = tr ("inactive");
			break;
		case CPSComposing:
			chatState = tr ("composing");
			break;
		case CPSPaused:
			chatState = tr ("paused composing");
			break;
		case CPSGone:
			chatState = tr ("left the conversation");
			break;
		default:
			break;
		}
		if (!chatState.isEmpty ())
			text += " (" + chatState + ")";

		Ui_.EntryInfo_->setText (text);
	}

	void ChatTab::handleViewLinkClicked (QUrl url, bool raise)
	{
		auto proxy = std::make_shared<Util::DefaultHookProxy> ();
		emit hookLinkClicked (proxy, this, url);
		if (proxy->IsCancelled ())
			return;

		if (url.scheme () != "azoth")
		{
			Core::Instance ().HandleURLGeneric (url, raise, GetEntry<ICLEntry> ());
			return;
		}

		const auto& host = url.host ();
		if (host == "insertnick")
		{
			const Util::PlainTextString nick { QUrlQuery { url }.queryItemValue ("nick", QUrl::FullyDecoded) };
			InsertNick (nick);

			if (EntryId_)
				Util::Visit (*EntryId_,
						[&] (const GlobalPersistentId& id)
						{
							if (!GetMucParticipants (Entries_, id).contains (nick))
							{
								const auto& e = Util::MakeNotification ("Azoth",
										Util::PlainTextString { tr ("%1 isn't present in this conference at the moment.") }
											.Arg (Util::Name (nick)),
										Priority::Warning);
								GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
							}
						},
						[&] (const GlobalConventionalId&)
						{
							qWarning () << "inserting nick into a MUC with no persistent ID:" << EntryId_;
						});
		}
		else
			qWarning () << "unknown host:" << host;
	}

	void ChatTab::InsertNick (const Util::PlainTextString& nick)
	{
		const QString& post = XmlSettingsManager::Instance ()
				.property ("PostAddressText").toString ();
		QTextCursor cursor = Ui_.MsgEdit_->textCursor ();
		cursor.insertText (cursor.atStart () ?
				nick.GetPlainText () + post + " " :
				" " + nick.GetPlainText () + " ");
		Ui_.MsgEdit_->setFocus ();
	}

	void ChatTab::handleHistoryUp ()
	{
		if (CurrentHistoryPosition_ == MsgHistory_.size () - 1)
			return;

		Ui_.MsgEdit_->setText (MsgHistory_
					.at (++CurrentHistoryPosition_));
	}

	void ChatTab::handleHistoryDown ()
	{
		if (CurrentHistoryPosition_ == -1)
			return;

		if (CurrentHistoryPosition_-- == 0)
			Ui_.MsgEdit_->clear ();
		else
			Ui_.MsgEdit_->setText (MsgHistory_
						.at (CurrentHistoryPosition_));

		Ui_.MsgEdit_->moveCursor (QTextCursor::End);
	}

	void ChatTab::handleGotLastMessages (QObject *entryObj, const QList<QObject*>& messages)
	{
		if (entryObj != GetEntry<QObject> ())
			return;

		const auto entry = GetEntry<ICLEntry> ();
		auto rMsgs = entry->GetAllMessages ();
		std::reverse (rMsgs.begin (), rMsgs.end ());

		for (const auto msgObj : messages)
		{
			const auto msg = qobject_cast<IMessage*> (msgObj);
			const auto& dt = msg->GetDateTime ();

			if (std::any_of (rMsgs.begin (), rMsgs.end (),
					[msg] (IMessage *tMsg)
					{
						return tMsg->GetDirection () == msg->GetDirection () &&
								tMsg->GetBody () == msg->GetBody () &&
								std::abs (tMsg->GetDateTime ().secsTo (msg->GetDateTime ())) < 5;
					}))
				continue;

			if (HistoryMessages_.isEmpty () ||
					HistoryMessages_.last ()->GetDateTime () <= dt)
				HistoryMessages_ << msg;
			else
			{
				auto pos = std::find_if (HistoryMessages_.begin (), HistoryMessages_.end (),
						[dt] (IMessage *msg) { return msg->GetDateTime () > dt; });
				HistoryMessages_.insert (pos, msg);
			}
		}

		if (!messages.isEmpty ())
			PrepareTheme ();

		disconnect (sender (),
				SIGNAL (gotLastMessages (QObject*, const QList<QObject*>&)),
				this,
				SLOT (handleGotLastMessages (QObject*, const QList<QObject*>&)));
	}

	void ChatTab::handleSendButtonVisible ()
	{
		Ui_.SendButton_->setVisible (XmlSettingsManager::Instance ().property ("SendButtonVisible").toBool ());
	}

	void ChatTab::handleAccountStyleChanged (IAccount *acc)
	{
		auto entry = GetEntry<ICLEntry> ();
		if (!entry)
			return;

		if (entry->GetParentAccount () != acc)
			return;

		PrepareTheme ();
	}

	template<typename T>
	T* ChatTab::GetEntry () const
	{
		return Entries_.GetEntryOrNull<T> (EntryId_);
	}

	DndUtil::DndContext ChatTab::GetDndContext ()
	{
		return
		{
			.Entries_ = Entries_,
			.Tabs_ = *Core::Instance ().GetChatTabsManager (),
			.Transfers_ = *Core::Instance ().GetTransferJobManager (),
			.Parent_ = this,
		};
	}

	namespace
	{
		bool IsTransitionAllowed (ChatTab::InteractionState from, ChatTab::InteractionState to)
		{
			// TODO C++26 reflection: enum size compile-time computation and checks
			constexpr std::array<std::array<bool, 4>, 4> table
			{
				{
					// From  \  To   | None  | Current | Active | Attended
					/* None     */ { { false,   true,    false,   false } },
					/* Current  */ { { true,    false,   true,    true  } },
					/* Active   */ { { true,    true,    false,   true  } },
					/* Attended */ { { true,    true,    true,    false } },
				}
			};

			return table [static_cast<int> (from)] [static_cast<int> (to)];
		}
	}

	void ChatTab::SetInteractionState (InteractionState state, std::source_location loc)
	{
		if (state == InteractionState_)
			return;

		if (!IsTransitionAllowed (InteractionState_, state))
		{
			Util::LogAt (loc).warning () << "invalid transition from" << InteractionState_ << " to " << state;
			return;
		}

		InteractionState_ = state;
		if (state >= InteractionState::Attended)
		{
			// TODO some of these should really go through the unread manager
			NumUnreadMsgs_ = 0;
			HadHighlight_ = false;
			if (const auto entry = GetEntry<ICLEntry> ())
			{
				Core::Instance ().FrameFocused (entry->GetQObject (), Ui_.View_->page ());
				Core::Instance ().GetUnreadQueueManager ()->ClearMessagesForEntry (*entry);
				entry->MarkMsgsRead ();
			}
			ReformatTitle ();
		}
	}

	void ChatTab::InitInteractionFilter ()
	{
		constexpr auto installOnSubtree = [] (QWidget& root, QObject& filter)
		{
			root.installEventFilter (&filter);
			for (const auto child : root.findChildren<QWidget*> ())
				child->installEventFilter (&filter);
		};

		const auto interactionFilter = Util::MakeLambdaEventFilter ([this, installOnSubtree] (const QEvent *ev, QObject& filter)
				{
					switch (ev->type ())
					{
					case QEvent::ChildAdded:
						if (const auto w = qobject_cast<QWidget*> (static_cast<const QChildEvent*> (ev)->child ()))
							installOnSubtree (*w, filter);
						break;
					case QEvent::KeyRelease:
					case QEvent::MouseButtonRelease:
						UserRequestedInteraction ();
						break;
					default:
						break;
					}
					return false;
				},
				*this);
		installOnSubtree (*this, *interactionFilter);
	}

	void ChatTab::BuildBasicActions ()
	{
		auto sm = Core::Instance ().GetShortcutManager ();
		const auto& infos = sm->GetActionInfo ();

		const auto& clearInfo = infos ["org.LeechCraft.Azoth.ClearChat"];
		QAction *clearAction = new QAction (clearInfo.Text_, this);
		clearAction->setProperty ("ActionIcon", "edit-clear-history");
		clearAction->setShortcuts (clearInfo.GetAllShortcuts ());
		connect (clearAction,
				SIGNAL (triggered ()),
				this,
				SLOT (clearChat ()));
		TabToolbar_->addAction (clearAction);
		sm->RegisterAction ("org.LeechCraft.Azoth.ClearChat", clearAction);

		const auto& backInfo = infos ["org.LeechCraft.Azoth.ScrollHistoryBack"];
		QAction *historyBack = new QAction (backInfo.Text_, this);
		historyBack->setProperty ("ActionIcon", "go-previous");
		historyBack->setShortcuts (backInfo.GetAllShortcuts ());
		connect (historyBack,
				SIGNAL (triggered ()),
				this,
				SLOT (handleHistoryBack ()));
		TabToolbar_->addAction (historyBack);
		sm->RegisterAction ("org.LeechCraft.Azoth.ScrollHistoryBack", historyBack);

		TabToolbar_->addSeparator ();

		TabToolbar_->addAction (&MsgFormatter_->GetToggle ());

		ToggleRichText_ = new QAction (tr ("Enable rich text"), this);
		ToggleRichText_->setProperty ("ActionIcon", "text-enriched");
		ToggleRichText_->setCheckable (true);
		if (EntryId_)
			ToggleRichText_->setChecked (CheckWithDefaultValue (*EntryId_, "RichTextStates", "ShowRichTextMessageBody"));
		connect (ToggleRichText_,
				SIGNAL (toggled (bool)),
				this,
				SLOT (handleRichTextToggled ()));
		TabToolbar_->addAction (ToggleRichText_);
		TabToolbar_->addSeparator ();

		const auto& quoteInfo = infos ["org.LeechCraft.Azoth.QuoteSelected"];
		QAction *quoteSelection = new QAction (tr ("Quote selection"), this);
		quoteSelection->setProperty ("ActionIcon", "mail-reply-sender");
		quoteSelection->setShortcuts (quoteInfo.GetAllShortcuts ());
		connect (quoteSelection,
				SIGNAL (triggered ()),
				this,
				SLOT (handleQuoteSelection ()));
		TabToolbar_->addAction (quoteSelection);
		TabToolbar_->addSeparator ();
		sm->RegisterAction ("org.LeechCraft.Azoth.QuoteSelected", quoteSelection);

		Ui_.View_->SetQuoteAction (quoteSelection);

		const auto& openLinkInfo = infos ["org.LeechCraft.Azoth.OpenLastLink"];
		auto shortcut = new QShortcut (openLinkInfo.Seq_,
				this, SLOT (handleOpenLastLink ()), 0, Qt::WidgetWithChildrenShortcut);
		sm->RegisterShortcut ("org.LeechCraft.Azoth.OpenLastLink", openLinkInfo, shortcut);
	}

	void ChatTab::InitEntrySpecific ()
	{
		const auto entry = GetEntry<ICLEntry> ();

		if (IsMUC_)
		{
			TabIcon_ = QIcon ("lcicons:/plugins/azoth/resources/images/azoth.svg");
			Ui_.AvatarLabel_->hide ();

			const int height = Util::AvailableGeometry (QCursor::pos ()).height ();
			MUCEventLog_->setWindowTitle (tr ("MUC log for %1").arg (FormatNameWithAddress (*entry).GetPlainText ()));
			MUCEventLog_->setStyleSheet ("background-color: rgb(0, 0, 0);");
			MUCEventLog_->resize (600, height * 2 / 3);

			XmlSettingsManager::Instance ().RegisterObject ("SeparateMUCEventLogWindow",
					this, "handleSeparateMUCLog");
			handleSeparateMUCLog (true);
		}
		else
		{
			Ui_.SubjectButton_->hide ();
			Ui_.MUCEventsButton_->hide ();
			TabIcon_ = ResourcesManager::Instance ().GetIconForState (entry->GetStatus ().State_);

			if (entry->GetAllMessages ().size () <= 100)
				ResyncLogs ();
		}
	}

	void ChatTab::ReinitEntry ()
	{
		const auto entry = GetEntry<ICLEntry> ();
		auto& emitter = entry->GetCLEntryEmitter ();
		connect (&emitter,
				&Emitters::CLEntry::statusChanged,
				this,
				&ChatTab::handleStatusChanged);
		connect (&emitter,
				&Emitters::CLEntry::availableVariantsChanged,
				this,
				&ChatTab::handleVariantsChanged);
		connect (&emitter,
				&Emitters::CLEntry::nameChanged,
				this,
				&ChatTab::ReformatTitle);

		handleVariantsChanged (entry->Variants ());

		Ui_.EntryInfo_->setText (FormatNameWithAddress (*entry).UnsafeUnwrap ());

		const auto& accName = entry->GetParentAccount ()->GetAccountName ();
		Ui_.AccountName_->setText (accName);

		const auto adapter = ChatEventsAdapter::MakeFor (*entry, this);
		connect (entry->GetQObject (),
				&QObject::destroyed,
				adapter,
				&QObject::deleteLater);
		connect (adapter,
				&ChatEventsAdapter::gotEvent,
				this,
				[this, entryObj = entry->GetQObject ()] (const ChatEvent& event)
				{
					const auto source = Core::Instance ().GetCurrentChatStyle (entryObj);
					source->Append (Ui_.View_->page (), event);
				});

		ReinitEntryTypeSpecific ();

		SetEnabled (true);
	}

	void ChatTab::HandleEntryRemoval ()
	{
		SetEnabled (false);
	}

	void ChatTab::ResyncLogs ()
	{
		qDeleteAll (HistoryMessages_);
		HistoryMessages_.clear ();
		qDeleteAll (CoreMessages_);
		CoreMessages_.clear ();
		DummyMsgManager::Instance ().ClearMessages (GetEntry<QObject> ());
		LastDateTime_ = QDateTime ();

		const auto autoNum = XmlSettingsManager::Instance ().property ("ShowLastNMessages").toInt ();
		if (const auto num = std::max (ScrollbackPos_, autoNum))
			RequestLogs (num);
	}

	void ChatTab::InitAvatar ()
	{
		SetAvatar ({});
		RerequestAvatar ();
		connect (AvatarsManager_,
				&AvatarsManager::avatarInvalidated,
				this,
				[this] (QObject *entryObj)
				{
					if (entryObj == GetEntry<QObject> ())
						RerequestAvatar ();
				});
	}

	namespace
	{
		constexpr auto AvatarSize = 18;
	}

	Util::ContextTask<void> ChatTab::RerequestAvatar ()
	{
		if (!EntryId_)
			co_return;

		co_await Util::AddContext { CoroContext_ };
		auto img = co_await AvatarsManager_->GetAvatarImage (*EntryId_, IAvatarsManager::Scaled { AvatarSize });
		SetAvatar (std::move (img).value_or ({}));
	}

	void ChatTab::SetAvatar (QImage&& image)
	{
		if (image.isNull ())
			image = ResourcesManager::Instance ().GetDefaultAvatar (AvatarSize);

		LastAvatar_ = image;
		auto px = QPixmap::fromImage (std::move (image));
		Ui_.AvatarLabel_->setPixmap (px);
		Ui_.AvatarLabel_->resize (px.size ());
		Ui_.AvatarLabel_->setMaximumSize (px.size ());
	}

	void ChatTab::ReinitEntryTypeSpecific ()
	{
		if (IsMUC_ )
		{
			HandleMUCParticipantsChanged ();

			auto& emitter = GetEntry<IMUCEntry> ()->GetMUCEntryEmitter ();
			connect (&emitter,
					&Emitters::MUCEntry::participantJoined,
					this,
					&ChatTab::HandleMUCParticipantsChanged);
			connect (&emitter,
					&Emitters::MUCEntry::participantLeft,
					this,
					&ChatTab::HandleMUCParticipantsChanged);
		}
		else
			connect (&GetEntry<ICLEntry> ()->GetCLEntryEmitter (),
					&Emitters::CLEntry::chatPartStateChanged,
					this,
					&ChatTab::handleChatPartStateChanged);
	}

	void ChatTab::InitExtraActions ()
	{
		const auto e = GetEntry<ICLEntry> ();
		[[maybe_unused]] const auto accObj = e->GetParentAccount ()->GetQObject ();

#ifdef ENABLE_MEDIACALLS
		if (qobject_cast<ISupportMediaCalls*> (accObj) &&
				e->GetEntryType () == ICLEntry::EntryType::Chat)
		{
			Call_ = new QAction (tr ("Call..."), this);
			Call_->setProperty ("ActionIcon", "call-start");
			connect (Call_,
					SIGNAL (triggered ()),
					this,
					SLOT (handleCallRequested ()));
			TabToolbar_->addAction (Call_);

			connect (accObj,
					SIGNAL (called (QObject*)),
					this,
					SLOT (handleCall (QObject*)));

			if (const auto entry = GetEntry<ICLEntry> ())
				for (auto object : Core::Instance ().GetCallManager ()->GetCallsForEntry (*entry))
					handleCall (object);
		}
#endif

		AddManagedActions (true);
	}

	void ChatTab::AddManagedActions (bool first)
	{
		QList<QAction*> coreActions;
		const auto manager = Core::Instance ().GetActionsManager ();
		for (const auto action : manager->GetEntryActions (GetEntry<ICLEntry> ()))
			if (manager->GetAreasForAction (action).contains (ActionsManager::CLEAAToolbar))
				coreActions << action;

		if (!first)
		{
			const auto& toolbarActions = TabToolbar_->actions ();
			for (auto i = coreActions.begin (); i != coreActions.end (); )
				if (toolbarActions.contains (*i))
					i = coreActions.erase (i);
				else
					++i;
		}

		if (coreActions.isEmpty ())
			return;

		if (!first)
			TabToolbar_->addSeparator ();
		TabToolbar_->addActions (coreActions);
	}

	void ChatTab::InitMsgEdit (const ICLEntry& entry)
	{
#ifndef Q_OS_MAC
		const auto histModifier = Qt::CTRL;
#else
		const auto histModifier = Qt::ALT;
#endif
		QShortcut *histUp = new QShortcut (histModifier | Qt::Key_Up,
				Ui_.MsgEdit_, 0, 0, Qt::WidgetShortcut);
		connect (histUp,
				SIGNAL (activated ()),
				this,
				SLOT (handleHistoryUp ()));

		QShortcut *histDown = new QShortcut (histModifier | Qt::Key_Down,
				Ui_.MsgEdit_, 0, 0, Qt::WidgetShortcut);
		connect (histDown,
				SIGNAL (activated ()),
				this,
				SLOT (handleHistoryDown ()));

		connect (Ui_.MsgEdit_,
				&TextEdit::messageSendRequested,
				this,
				&ChatTab::messageSend);
		connect (Ui_.MsgEdit_,
				&TextEdit::scrollRequested,
				this,
				[this] (int direction) { Ui_.View_->page ()->runJavaScript ("ScrollPage(%1);"_qs.arg (direction)); });

		connect (Ui_.MsgEdit_,
				&QTextEdit::textChanged,
				this,
				[this]
				{
					Ui_.CharCounter_->setText (QString::number (Ui_.MsgEdit_->toPlainText ().size ()));
					emit composingTextChanged (Ui_.MsgEdit_->toPlainText ());
					emit tabRecoverDataChanged ();
				});

		MsgEditAutocompleter_ = new MsgEditAutocompleter (entry.GetGlobalStrongestId (), *Ui_.MsgEdit_, Entries_);

		MsgFormatter_ = new MsgFormatterWidget { entry.GetGlobalStrongestId (), *Ui_.MsgEdit_ };
		XmlSettingsManager::Instance ().RegisterObject ("RichFormatterPosition", this,
				[this] (const QString& posStr)
				{
					const int pos = Ui_.MainLayout_->indexOf (Ui_.View_) + (posStr == "belowEdit"_ql ? 2 : 1);
					Ui_.MainLayout_->insertWidget (pos, MsgFormatter_);
				});
	}

	void ChatTab::RegisterSettings ()
	{
		XmlSettingsManager::Instance ().RegisterObject ("SendButtonVisible",
				this, "handleSendButtonVisible");
		handleSendButtonVisible ();
	}

	void ChatTab::RequestLogs (int num)
	{
		ICLEntry *entry = GetEntry<ICLEntry> ();
		if (!entry)
		{
			qWarning () << "null entry for" << EntryId_;
			return;
		}

		const auto& histories = Core::Instance ().GetProxy ()->
				GetPluginsManager ()->GetAllCastableRoots<IHistoryPlugin*> ();
		for (const auto histObj : histories)
		{
			const auto hist = qobject_cast<IHistoryPlugin*> (histObj);
			if (!hist->IsHistoryEnabledFor (*entry))
				continue;

			connect (histObj,
					SIGNAL (gotLastMessages (QObject*, const QList<QObject*>&)),
					this,
					SLOT (handleGotLastMessages (QObject*, const QList<QObject*>&)),
					Qt::UniqueConnection);

			hist->RequestLastMessages (*entry, num);
		}
	}

	namespace
	{
		bool IsSameDay (const QDateTime& dt, const IMessage& msg)
		{
			return dt.date () == msg.GetDateTime ().date ();
		}
	}

	void ChatTab::AppendMessage (const SomeMessage& someMsg)
	{
		const auto& msg = Util::Visit (someMsg, [] (const auto& val) -> decltype (auto) { return val.Msg_; });

		const auto parent = qobject_cast<ICLEntry*> (msg.ParentCLEntry ());

		Util::DefaultHookProxy_ptr proxy (new Util::DefaultHookProxy);
		emit hookGonnaAppendMsg (proxy, msg.GetQObject ());
		if (proxy->IsCancelled ())
			return;

		if (XmlSettingsManager::Instance ().property ("SeparateMUCEventLogWindow").toBool () &&
				(!parent || parent->GetEntryType () == ICLEntry::EntryType::MUC) &&
				(msg.GetMessageType () != IMessage::Type::MUCMessage &&
					msg.GetMessageType () != IMessage::Type::ServiceMessage))
		{
			const auto& dt = msg.GetDateTime ().toString ("HH:mm:ss.zzz");
			MUCEventLog_->append (QString ("<font color=\"#56ED56\">[%1] %2</font>")
						.arg (dt)
						.arg (FormatterProxyObject {}.EscapeBody (msg.GetBody (), msg.GetEscapePolicy ())));
			return;
		}

		const auto frame = Ui_.View_->page ();

		const bool isAttendedChat = InteractionState_ >= InteractionState::Attended;

		if (!LastDateTime_.isNull () && !IsSameDay (LastDateTime_, msg) && parent)
		{
			auto datetime = msg.GetDateTime ();
			const auto& thisDate = datetime.date ();
			const auto& str = QLocale ().toString (thisDate, QLocale::LongFormat);

			datetime.setTime ({0, 0});

			auto coreMessage = new CoreMessage (str, datetime,
					IMessage::Type::ServiceMessage, IMessage::Direction::In, parent->GetQObject (), this);
			ChatMsgAppendInfo coreInfo
			{
				false,
				false,
				isAttendedChat,
				ToggleRichText_->isChecked (),
				Account_
			};
			Core::Instance ().AppendMessageByTemplate (frame, coreMessage, coreInfo);
			CoreMessages_ << coreMessage;
		}

		LastDateTime_ = msg.GetDateTime ();

		auto [isHighlightMsg, isUnread] = Util::Visit (someMsg,
				[] (const SentMessage&) { return std::pair { false, false }; },
				[] (const HistoricMessage& smsg) { return std::pair { IsHighlight (smsg.Msg_), smsg.IsUnread_ }; },
				[] (const IncomingMessage& smsg) { return std::pair { smsg.Info_.IsHighlight_, smsg.Info_.IsUnread_ }; });

		const ChatMsgAppendInfo info
		{
			isHighlightMsg,
			isUnread,
			isAttendedChat,
			ToggleRichText_->isChecked (),
			Account_
		};

		const auto& links = FormatterProxyObject {}.FindLinks (msg.GetBody ());
		if (!links.isEmpty ())
			LastLink_ = links.last ();

		if (!Core::Instance ().AppendMessageByTemplate (frame, msg.GetQObject (), info))
			qWarning () << Q_FUNC_INFO
					<< "unhandled append message :(";
	}

	QString ChatTab::ReformatTitle ()
	{
		if (!GetEntry<ICLEntry> ())
		{
			qWarning () << Q_FUNC_INFO
					<< "GetEntry<ICLEntry> returned NULL";
			return {};
		}

		QString title = GetEntry<ICLEntry> ()->GetEntryName ().UnsafeUnwrap ();
		if (NumUnreadMsgs_)
			title.prepend (QString ("(%1) ")
					.arg (NumUnreadMsgs_));
		if (HadHighlight_)
			title.prepend ("* ");
		emit changeTabName (title);

		QStringList path ("Azoth");
		switch (GetEntry<ICLEntry> ()->GetEntryType ())
		{
		case ICLEntry::EntryType::Chat:
			path << tr ("Chat");
			break;
		case ICLEntry::EntryType::MUC:
			path << tr ("Conference");
			break;
		case ICLEntry::EntryType::PrivateChat:
			path << tr ("Private chat");
			break;
		case ICLEntry::EntryType::UnauthEntry:
			path << tr ("Unauthorized user");
			break;
		}

		path << title;

		setProperty ("WidgetLogicalPath", path);

		return title;
	}

	void ChatTab::prepareMessageText (const QString& text)
	{
		Ui_.MsgEdit_->setText (text);
		Ui_.MsgEdit_->moveCursor (QTextCursor::End);
	}

	void ChatTab::appendMessageText (const QString& text)
	{
		prepareMessageText (Ui_.MsgEdit_->toPlainText () + text);
	}

	void ChatTab::insertMessageText (const QString& text)
	{
		Ui_.MsgEdit_->textCursor ().insertText (text);
	}

	void ChatTab::selectVariant (const QString& var)
	{
		const int idx = Ui_.VariantBox_->findText (var);
		if (idx == -1)
			return;

		Ui_.VariantBox_->setCurrentIndex (idx);
	}

	QTextEdit* ChatTab::getMsgEdit ()
	{
		return Ui_.MsgEdit_;
	}

	void ChatTab::on_MUCEventsButton__toggled (bool on)
	{
		MUCEventLog_->setVisible (on);
		if (!on)
			return;

		MUCEventLog_->move (Util::FitRectScreen (QCursor::pos () + QPoint (2, 2),
					MUCEventLog_->size ()));
	}

	void ChatTab::handleSeparateMUCLog (bool initial)
	{
		MUCEventLog_->clear ();
		const bool isSep = XmlSettingsManager::Instance ().property ("SeparateMUCEventLogWindow").toBool ();

		Ui_.MUCEventsButton_->setVisible (isSep);
		if (!initial)
			PrepareTheme ();
	}

	void ChatTab::handleChatWindowSearch (const QString& text)
	{
		ChatFinder_->SetText (text);
		ChatFinder_->FindNext ();

		ChatFinder_->show ();
	}

	void ChatTab::UpdateStateIcon ()
	{
		emit changeTabIcon (TabIcon_);
	}

	template QObject* ChatTab::GetEntry<QObject> () const;
	template ICLEntry* ChatTab::GetEntry<ICLEntry> () const;
	template IMUCEntry* ChatTab::GetEntry<IMUCEntry> () const;
}
}
