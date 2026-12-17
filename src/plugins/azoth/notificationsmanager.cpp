/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "notificationsmanager.h"
#include <utility>
#include <QMainWindow>
#include <util/gui/util.h>
#include <util/sll/enumarray.h>
#include <util/sll/prelude.h>
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include <util/sll/visitor.h>
#include <util/xpc/util.h>
#include <util/xpc/notificationactionhandler.h>
#include <util/xpc/defaulthookproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <util/xpc/an/constants.h>
#include <util/xpc/an/entityfields.h>
#include <util/xpc/entityconstants.h>
#include <interfaces/media/audiostructs.h>
#include "interfaces/azoth/iclentry.h"
#include "interfaces/azoth/iaccount.h"
#include "interfaces/azoth/imessage.h"
#include "interfaces/azoth/iadvancedclentry.h"
#include "interfaces/azoth/iextselfinfoaccount.h"
#include "interfaces/azoth/isupportmood.h"
#include "interfaces/azoth/isupportactivity.h"
#include "interfaces/azoth/isupportgeolocation.h"
#include "interfaces/azoth/ihavecontacttune.h"
#include "interfaces/azoth/ihavecontactmood.h"
#include "interfaces/azoth/ihavecontactactivity.h"
#include "interfaces/azoth/moodinfo.h"
#include "interfaces/azoth/activityinfo.h"
#include "util/azoth/anconstants.h"
#include "util/azoth/util.h"
#include "components/dialogs/activitydialog.h"
#include "components/dialogs/joinconferencedialog.h"
#include "components/dialogs/mooddialog.h"
#include "components/managers/entriesmanager.h"
#include "components/util/entries.h"
#include "components/util/misc.h"
#include "xmlsettingsmanager.h"
#include "core.h"
#include "chattabsmanager.h"
#include "proxyobject.h"
#include "avatarsmanager.h"

namespace LC
{
namespace Azoth
{
	QList<AN::FieldData> NotificationsManager::GetANFields ()
	{
		const QStringList havingMsgField
		{
			AN::TypeIMMUCHighlight,
			AN::TypeIMMUCMsg,
			AN::TypeIMIncMsg,
			AN::TypeIMIncFile,
			AN::TypeIMAttention,
			AN::TypeIMSubscrGrant,
			AN::TypeIMSubscrRevoke,
			AN::TypeIMSubscrRequest,
			AN::TypeIMStatusChange,
		};

		const QStringList havingSourceFields
		{
			AN::TypeIMMUCHighlight,
			AN::TypeIMMUCMsg,
			AN::TypeIMIncMsg,
			AN::TypeIMIncFile,
			AN::TypeIMAttention,
			AN::TypeIMSubscrGrant,
			AN::TypeIMSubscrRevoke,
			AN::TypeIMSubscrRequest,
			AN::TypeIMStatusChange,
			AN::TypeIMEventTuneChange,
			AN::TypeIMEventMoodChange,
			AN::TypeIMEventActivityChange,
			AN::TypeIMEventLocationChange,
			AN::TypeIMTyping,
		};

		return
		{
			{
				.ID_ = Fields::Msg,
				.Name_ = tr ("Message body"),
				.Description_ = tr ("Original human-readable message body."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingMsgField,
			},
			{
				.ID_ = Fields::SourceName,
				.Name_ = tr ("Sender name"),
				.Description_ = tr ("Human-readable name of the sender of the message."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingSourceFields,
			},
			{
				.ID_ = Fields::SourceAccountId,
				.Name_ = tr ("Sender account"),
				.Description_ = tr ("The account to which the sender belongs."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingSourceFields,
				.AllowedValues_ = Util::Map (Core::Instance ().GetAccounts (),
						[] (IAccount *acc) { return AN::FieldData::AllowedValue { acc->GetAccountId ().ToString (), acc->GetAccountName () }; }),
			},
			{
				.ID_ = Fields::SourceHumanReadableAddress,
				.Name_ = tr ("Sender address"),
				.Description_ = tr ("Human-readable address of the sender (protocol-specific)."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingSourceFields,
			},
			{
				.ID_ = Fields::SourceGroups,
				.Name_ = tr ("Sender groups"),
				.Description_ = tr ("Groups to which the sender belongs."),
				.Type_ = QMetaType::QStringList,
				.EventTypes_ = havingSourceFields,
			},
			{
				.ID_ = Fields::RoomName,
				.Name_ = tr ("Room name"),
				.Description_ = tr ("Human-readable name of the room the event happened in."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingSourceFields,
			},
			{
				.ID_ = Fields::RoomHumanReadableAddress,
				.Name_ = tr ("Room address"),
				.Description_ = tr ("Human-readable address of the room the event happened in."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = havingSourceFields,
			},
			{
				.ID_ = Fields::NewStatus,
				.Name_ = tr ("New status"),
				.Description_ = tr ("The new status string of the contact."),
				.Type_ = QMetaType::QString,
				.EventTypes_ = { AN::TypeIMStatusChange },
				.AllowedValues_ = Util::Map (QList { SOnline, SChat, SAway, SDND, SXA, SOffline },
						[] (State st) { return AN::FieldData::AllowedValue { StateToId (st), StateToString (st) }; }),
			},
		};
	}

	namespace
	{
		template<typename T>
		using Extractor = T (*) (const ICLEntry&);

		template<typename T>
		struct EntryField
		{
			const QString& Id_;
			Extractor<T> Get_;
		};

		namespace Extract
		{
			QString Name (const ICLEntry& e) { return e.GetEntryName (); }
			QString AccountId (const ICLEntry& e) { return e.GetParentAccount ()->GetAccountId ().ToString (); }
			QString HumanReadableAddress (const ICLEntry& e) { return e.GetHumanReadableAddress (); }
			QStringList Groups (const ICLEntry& e) { return e.Groups (); }

			GlobalStrongestId GlobalStrongestId (const ICLEntry& e) { return e.GetGlobalStrongestId (); }
		}

		namespace Source
		{
			const EntryField Name { Fields::SourceName, &Extract::Name };
			const EntryField AccountId { Fields::SourceAccountId, &Extract::AccountId };
			const EntryField HumanReadableAddress { Fields::SourceHumanReadableAddress, &Extract::HumanReadableAddress };
			const EntryField Groups { Fields::SourceGroups, &Extract::Groups };

			namespace Internal
			{
				const EntryField GlobalStrongestId { Fields::Internal::SourceGlobalStrongestId, &Extract::GlobalStrongestId };
			}
		}

		namespace Room
		{
			const EntryField Name { Fields::RoomName, &Extract::Name };
			const EntryField HumanReadableAddress { Fields::RoomHumanReadableAddress, &Extract::HumanReadableAddress };

			namespace Internal
			{
				const EntryField GlobalStrongestId { Fields::Internal::RoomGlobalStrongestId, &Extract::GlobalStrongestId };
			}
		}

		std::pair<QString, AN::ValueMatcher> MatcherFor (const EntryField<QString>& field, const ICLEntry& entry)
		{
			return { field.Id_, AN::StringValueMatcher { field.Get_ (entry) } };
		}

		template<typename... Fs>
		QVariantMap FieldsOf (const ICLEntry& entry, const Fs&... fields)
		{
			return { { fields.Id_, QVariant::fromValue (fields.Get_ (entry)) }... };
		}
	}

	QVariantMap NotificationsManager::SourceFields (const ICLEntry& entry)
	{
		return FieldsOf (entry,
				Source::Name,
				Source::AccountId,
				Source::HumanReadableAddress,
				Source::Groups,
				Source::Internal::GlobalStrongestId);
	}

	QVariantMap NotificationsManager::RoomFields (const IMUCEntry& room)
	{
		return FieldsOf (room.AsCLEntry (),
				Room::Name,
				Room::HumanReadableAddress,
				Room::Internal::GlobalStrongestId);
	}

	NotificationsManager::NotificationsManager (AvatarsManager *am,
			const AccountsManager& accounts,
			const EntriesManager& entries,
			const MessagesManager& messages,
			ChatTabsManager& tabs,
			QObject *parent)
	: QObject { parent }
	, EntityMgr_ { *GetProxyHolder ()->GetEntityManager () }
	, AvatarsMgr_ { am }
	, EntriesMgr_ { entries }
	, TabsMgr_ { tabs }
	{
		accounts.OnEachAccount (*this, std::bind_front (&NotificationsManager::AddAccount, this));

		connect (&messages,
				&MessagesManager::receivedMessage,
				this,
				&NotificationsManager::HandleMessage);
	}

	namespace
	{
		const auto EventTitle = "Azoth"_qs;

		void NotifyNonRosterUnsub (const QString& entryId, const QString& msg)
		{
			if (!XmlSettingsManager::Instance ().property ("NotifyAboutNonrosterUnsub").toBool ())
				return;

			const auto& name = Util::Name (entryId);
			const auto& str = msg.isEmpty () ?
					Util::PlainTextString { NotificationsManager::tr ("%1 unsubscribed from us.") }.Arg (name) :
					Util::PlainTextString { NotificationsManager::tr ("%1 unsubscribed from us: %2.") }
							.Arg (name, Util::PlainTextString { msg });
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (Util::MakeNotification (EventTitle, str, Priority::Info));
		}

		void SuggestJoiningMUC (IAccount *acc, QVariantMap ident)
		{
			const auto rootWM = Core::Instance ().GetProxy ()->GetRootWindowsManager ();
			const auto dia = new JoinConferenceDialog { { acc }, rootWM->GetPreferredWindow () };
			dia->SetJoinSource ({ acc, ident });
			dia->show ();
		}

		void HandleMUCInvitation (IAccount& acc, const QVariantMap& ident, const QString& inviter, const QString& reason)
		{
			const auto& name = ident ["HumanReadableName"].toString ();

			const auto str = reason.isEmpty () ?
					Util::PlainTextString { NotificationsManager::tr ("You have been invited to %1 by %2.") }
							.Arg (Util::Name (name), Util::Name (inviter)) :
					Util::PlainTextString { NotificationsManager::tr ("You have been invited to %1 by %2: %3") }
							.Arg (Util::Name (name), Util::Name (inviter), Util::PlainTextString { reason });

			auto e = Util::MakeNotification (EventTitle, str, Priority::Info);
			e.Additional_ [AN::EF::SenderID] = "org.LeechCraft.Azoth";
			e.Additional_ [AN::EF::EventCategory] = AN::CatIM;
			e.Additional_ [AN::EF::VisualPath] = QStringList (name);
			e.Additional_ [AN::EF::EventID] = "org.LC.Plugins.Azoth.Invited/" + name + '/' + inviter;
			e.Additional_ [AN::EF::EventType] = AN::TypeIMMUCInvite;
			e.Additional_ [AN::EF::Count] = 1;
			e.Additional_ [Fields::Msg] = reason;

			const auto& cancel = Util::MakeANCancel (e);

			const auto nh = new Util::NotificationActionHandler { e };
			nh->AddFunction (NotificationsManager::tr ("Join"),
					[&acc, ident, cancel]
					{
						SuggestJoiningMUC (&acc, ident);
						GetProxyHolder ()->GetEntityManager ()->HandleEntity (cancel);
					});
			nh->AddDependentObject (acc.GetQObject ());

			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
		}
	}

	void NotificationsManager::AddAccount (IAccount& acc)
	{
		auto& emitter = acc.GetAccountEmitter ();
		connect (&emitter,
				qOverload<const QString&, const QString&> (&Emitters::Account::itemUnsubscribed),
				this,
				&NotifyNonRosterUnsub);

		connect (&emitter,
				&Emitters::Account::mucInvitationReceived,
				this,
				std::bind_front (&HandleMUCInvitation, std::ref (acc)));

		connect (&emitter,
				&Emitters::Account::statusChanged,
				this,
				[this, &acc] (const EntryStatus& status)
				{
					if (status.State_ == SOffline)
						LastAccountStatusChange_.remove (&acc);
					else if (!LastAccountStatusChange_.contains (&acc))
						LastAccountStatusChange_ [&acc] = QDateTime::currentDateTime ();
				});
	}

	void NotificationsManager::AddCLEntry (QObject *entryObj)
	{
		auto& entry = qobject_ref_cast<ICLEntry> (entryObj);
		auto& emitter = entry.GetCLEntryEmitter ();
		connect (&emitter,
				&Emitters::CLEntry::statusChanged,
				this,
				std::bind_front (&NotificationsManager::HandleStatusChanged, this, &entry));

		if (qobject_cast<IAdvancedCLEntry*> (entryObj))
		{
			connect (entryObj,
					SIGNAL (attentionDrawn (const QString&, const QString&)),
					this,
					SLOT (handleAttentionDrawn (const QString&, const QString&)));
			connect (entryObj,
					SIGNAL (locationChanged (QString)),
					this,
					SLOT (handleLocationChanged (QString)));
		}

		if (qobject_cast<IHaveContactTune*> (entryObj))
			connect (entryObj,
					SIGNAL (tuneChanged (QString)),
					this,
					SLOT (handleTuneChanged (QString)));

		if (qobject_cast<IHaveContactMood*> (entryObj))
			connect (entryObj,
					SIGNAL (moodChanged (QString)),
					this,
					SLOT (handleMoodChanged (QString)));

		if (qobject_cast<IHaveContactActivity*> (entryObj))
			connect (entryObj,
					SIGNAL (activityChanged (QString)),
					this,
					SLOT (handleActivityChanged (QString)));

		const auto status = entry.GetStatus ();
		if (status.State_ != SOffline)
			HandleStatusChanged (&entry, status, entry.Variants ().value (0));
	}

	namespace
	{
		QList<std::pair<QString, AN::ValueMatcher>> WithEntryIdent (const ICLEntry& entry,
				std::initializer_list<std::pair<QString, AN::ValueMatcher>> extra = {})
		{
			QList result
			{
				MatcherFor (Source::AccountId, entry),
				MatcherFor (Source::HumanReadableAddress, entry),
			};
			result.append ({ extra });
			return result;
		}
	}

	void NotificationsManager::CreateChangesStateRule (const ICLEntry& entry)
	{
		const auto& e = Util::MakeANRule (tr ("Notify when %1 changes state").arg (FormatNameWithAddress (entry)),
				"org.LeechCraft.Azoth",
				AN::CatIM,
				{ AN::TypeIMStatusChange },
				AN::NotifyPersistent | AN::NotifyTransient | AN::NotifySingleShot,
				false,
				WithEntryIdent (entry));
		EntityMgr_.HandleEntity (e);
	}

	void NotificationsManager::CreateBecomesOnlineRule (const ICLEntry& entry)
	{
		const auto& e = Util::MakeANRule (tr ("Notify when %1 becomes online").arg (FormatNameWithAddress (entry)),
				"org.LeechCraft.Azoth",
				AN::CatIM,
				{ AN::TypeIMStatusChange },
				AN::NotifyPersistent | AN::NotifyTransient | AN::NotifySingleShot,
				false,
				WithEntryIdent (entry, { { Fields::NewStatus, AN::StringValueMatcher { StateToId (SOnline) } } }));
		EntityMgr_.HandleEntity (e);
	}

	void NotificationsManager::CreateParticipantEnterRule (const IMUCEntry& mucEntry, const QString& nick)
	{
		const auto& mucCLEntry = mucEntry.AsCLEntry ();
		const auto& ruleName = tr ("Notify when %1 joins %2").arg (nick, FormatNameWithAddress (mucCLEntry));
		const auto& e = Util::MakeANRule (ruleName,
				"org.LeechCraft.Azoth",
				AN::CatIM,
				{ AN::TypeIMStatusChange },
				AN::NotifyPersistent | AN::NotifyTransient | AN::NotifySingleShot,
				false,
				{
					{ Fields::SourceName, AN::StringValueMatcher { nick } },
					MatcherFor (Source::AccountId, mucCLEntry),
					MatcherFor (Room::HumanReadableAddress, mucCLEntry),
				});
		EntityMgr_.HandleEntity (e);
	}

	void NotificationsManager::HandleMessage (const IMessage& msg, const IncomingMessageInfo& info)
	{
		if (!info.IsUnread_)
			return;

		const bool showMsg = XmlSettingsManager::Instance ().property ("ShowMsgInNotifications").toBool ();

		const auto other = qobject_cast<ICLEntry*> (msg.OtherPart ());
		const auto parentCL = qobject_cast<ICLEntry*> (msg.ParentCLEntry ());

		const auto& body = FormatterProxyObject {}.EscapeBody (msg.GetBody (), msg.GetEscapePolicy ());

		auto title = EventTitle;
		const auto fmtEntryName = Util::FormatName (other->GetEntryName ());

		QString msgString;

		switch (msg.GetMessageType ())
		{
		case IMessage::Type::ChatMessage:
			if (showMsg)
			{
				title = other->GetEntryName ();
				msgString = body;
			}
			else
				msgString = tr ("%1 sent you a message.").arg (fmtEntryName);
			break;
		case IMessage::Type::MUCMessage:
			if (showMsg)
			{
				title = parentCL->GetEntryName ();
				msgString = fmtEntryName + ": " + body;
			}
			else if (info.IsHighlight_)
				msgString = tr ("%1 highlighted you in %2.")
						.arg (fmtEntryName, Util::FormatName (parentCL->GetEntryName ()));
			else
				msgString = tr ("%1 sent a message to %2.")
						.arg (fmtEntryName, Util::FormatName (parentCL->GetEntryName ()));
			break;
		default:
			return;
		}

		auto e = Util::MakeNotification (title, msgString, Priority::Info);

		if (msg.GetMessageType () == IMessage::Type::MUCMessage && !info.IsHighlight_)
			e.Mime_ += "+advanced";

		const auto conversation = msg.GetMessageType () == IMessage::Type::MUCMessage ?
				parentCL :
				other;

		if (msg.GetMessageType () == IMessage::Type::MUCMessage)
			e.Additional_ [AN::EF::EventType] = info.IsHighlight_ ? AN::TypeIMMUCHighlight : AN::TypeIMMUCMsg;
		else
			e.Additional_ [AN::EF::EventType] = AN::TypeIMIncMsg;

		// TODO this is wrong count for highlight messages
		e.Additional_ [AN::EF::Count] = ++UnreadCounts_ [conversation];
		e.Additional_ [Fields::Msg] = body;

		const auto nh = new Util::NotificationActionHandler { e, this };
		nh->AddFunction (tr ("Open chat"), [this, parentCL] { TabsMgr_.OpenChat (*parentCL, true); });
		nh->AddDependentObject (parentCL->GetQObject ());

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *conversation, .Actor_ = *other });
	}

	struct NotificationsManager::EntryEvent
	{
		ICLEntry& Conversation_;
		ICLEntry& Actor_ = Conversation_;

		QList<std::pair<QString, std::function<void ()>>> Actions_ {};

		struct TotalCount { int Count_; };
		struct Delta { int Delta_; };
		std::variant<TotalCount, Delta> Count_ = TotalCount { 1 };

		Priority Priority_ = Priority::Info;
		bool IsAdvanced_;
	};

	struct NotificationsManager::MessageData
	{
		QString MessagefulTitle_;
		Util::RichTextString MessagefulContent_;

		QString MessagelessTitle_;
		Util::PlainTextString MessagelessContent_;
	};

	struct NotificationsManager::PreparedData
	{
		QString Title_ = EventTitle;
		Util::RichTextString Body_;
		std::optional<Util::PlainTextString> Message_;
	};

	namespace
	{
		// TODO drop once the room comes from the event rather than the entry:
		// participants will be able to belong to several rooms.
		IMUCEntry* RoomOf (ICLEntry& entry)
		{
			if (entry.GetEntryType () == ICLEntry::EntryType::MUC)
				return &qobject_ref_cast<IMUCEntry> (entry.GetQObject ());

			if (const auto parent = entry.GetParentCLEntry ();
				parent && parent->GetEntryType () == ICLEntry::EntryType::MUC)
				return &qobject_ref_cast<IMUCEntry> (parent->GetQObject ());
			return nullptr;
		}

		int GetWindowOf (const ChatTabsManager& tabs, ICLEntry& entry)
		{
			int win = 0;
			const auto tab = tabs.GetChatTab (entry.GetGlobalStrongestId ());

			const auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
			if (tab)
				win = rootWM->GetWindowForTab (tab);
			if (!tab || win == -1)
			{
				const auto& tc = entry.GetEntryType () == ICLEntry::EntryType::MUC ?
						ChatTab::GetMUCTabClassInfo () :
						ChatTab::GetChatTabClassInfo ();
				win = rootWM->GetPreferredWindowIndex (tc.TabClass_);
			}
			return win;
		}

		QString AnTypeOf (const Notifications::AuthRequest&) { return AN::TypeIMSubscrRequest; }
		QString AnTypeOf (const Notifications::Typing&) { return AN::TypeIMTyping; }
		QString AnTypeOf (const Notifications::TheirSubscription& event)
		{
			using enum Notifications::TheirSubscription::Kind;
			return Util::MakeEnumArray ({
					std::pair { Subscribed, AN::TypeIMSubscrSub },
					std::pair { Unsubscribed, AN::TypeIMSubscrUnsub },
				}) [event.Kind_];
		}
		QString AnTypeOf (const Notifications::OurSubscription& event)
		{
			using enum Notifications::OurSubscription::Kind;
			return Util::MakeEnumArray ({
					std::pair { Granted, AN::TypeIMSubscrGrant },
					std::pair { Cancelled, AN::TypeIMSubscrRevoke },
				}) [event.Kind_];
		}

		const auto SenderId = "org.LeechCraft.Azoth"_qba;

		struct MustSpecialize {};

		template<typename>
		inline constexpr MustSpecialize EventId {};

		template<> inline const QString EventId<Notifications::AuthRequest> = "org.LC.Azoth.AuthRequest";
		template<> inline const QString EventId<Notifications::TheirSubscription> = "org.LC.Azoth.TheirSubscription";
		template<> inline const QString EventId<Notifications::OurSubscription> = "org.LC.Azoth.OurSubscription";
		template<> inline const QString EventId<Notifications::Typing> = "org.LC.Azoth.Typing";

		template<Notifications::KnownEvent Event>
		QString GetEventId (quint64 stableId)
		{
			return EventId<Event> + '/' + QString::number (stableId);
		}

		template<typename Event>
		QString GetEventId (const ICLEntry& conversation, const EntriesManager& entries)
		{
			return GetEventId<Event> (entries.GetSessionStableId (conversation));
		}

		template<Notifications::KnownEvent Event>
		void RunCancel (quint64 conversationStableId)
		{
			const auto& e = Util::MakeANCancel (SenderId, GetEventId<Event> (conversationStableId));
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
		}

		template<Notifications::KnownEvent... Events>
		void RunCancel (quint64 conversationStableId, Util::Typelist<Events...>)
		{
			(RunCancel<Events> (conversationStableId), ...);
		}
	}

	template<Notifications::KnownEvent Event>
	void NotificationsManager::Cancel (const ICLEntry& conversation)
	{
		RunCancel<Event> (EntriesMgr_.GetSessionStableId (conversation));
	}

	void NotificationsManager::CancelAll (quint64 conversationStableId)
	{
		RunCancel (conversationStableId, Notifications::AllEvents {});
	}

	template void NotificationsManager::Cancel<Notifications::AuthRequest> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::TheirSubscription> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::OurSubscription> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::Typing> (const ICLEntry&);

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::AuthRequest& event)
	{
		const auto& pattern = tr ("%1 requested subscription");
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.Actions_ =
					{
						{ tr ("Authorize"), [&] { AuthorizeEntry (*this, &conversation); } },
						{ tr ("Deny"), [&] { DenyAuthForEntry (*this, &conversation); } },
						{ tr ("View info"), [&] { conversation.ShowInfo (); } },
					},
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = tr ("Authorization request"),
					.MessagelessContent_ = { pattern.arg (FormatNameWithAddress (conversation)) },
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::TheirSubscription& event)
	{
		using enum Notifications::TheirSubscription::Kind;
		const auto pattern = Util::MakeEnumArray ({
				std::pair { Subscribed, tr ("%1 subscribed to us") },
				std::pair { Unsubscribed, tr ("%1 unsubscribed from us") },
			}) [event.Kind_];
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = tr ("Subscription change"),
					.MessagelessContent_ = { pattern.arg (FormatNameWithAddress (conversation)) },
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::OurSubscription& event)
	{
		using enum Notifications::OurSubscription::Kind;
		const auto pattern = Util::MakeEnumArray ({
				std::pair { Granted, tr ("%1 granted subscription") },
				std::pair { Cancelled, tr ("%1 cancelled our subscription") },
			}) [event.Kind_];
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = tr ("Subscription change"),
					.MessagelessContent_ = { pattern.arg (FormatNameWithAddress (conversation)) },
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::Typing& event)
	{
		const auto openAction = [&] { TabsMgr_.OpenChat (conversation, true); };
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.Actions_ = { { tr ("Open chat"), openAction } },
					.IsAdvanced_ = true,
				},
				{
					.Body_ = Util::PlainTextString { tr ("%1 started composing a message to you.").arg (conversation.GetEntryName ()) },
					.Message_ = {},
				});
	}

	template<Notifications::KnownEvent Event>
	void NotificationsManager::SendNotification (const Event& event, const EntryEvent& n, const MessageData& msg)
	{
		const auto showMsg = XmlSettingsManager::Instance ().property ("ShowMsgInNotifications").toBool ();
		const auto hasMessage = showMsg && !event.Message_.IsEmpty ();
		SendNotification (event, n,
				{
					.Title_ = hasMessage ? msg.MessagefulTitle_ : msg.MessagelessTitle_,
					.Body_ = hasMessage ? msg.MessagefulContent_ : msg.MessagelessContent_,
					.Message_ = event.Message_,
				});
	}

	template<Notifications::KnownEvent Event>
	void NotificationsManager::SendNotification (const Event& event, const EntryEvent& n, const PreparedData& data)
	{
		auto e = Util::MakeNotification (data.Title_,
				data.Body_,
				n.Priority_);

		if (n.IsAdvanced_)
			e.Mime_ += "+advanced"_qs;

		if (!n.Actions_.isEmpty ())
		{
			const auto nh = new Util::NotificationActionHandler { e };
			for (const auto& [name, fun] : n.Actions_)
				nh->AddFunction (name, fun);
			nh->AddDependentObject (n.Conversation_.GetQObject ());
		}

		const auto& convId = n.Conversation_.GetGlobalStrongestId ();

		e.Additional_ [AN::EF::SenderID] = SenderId;
		e.Additional_ [AN::EF::EventCategory] = AN::CatIM;
		e.Additional_ [AN::EF::EventType] = AnTypeOf (event);
		e.Additional_ [AN::EF::EventID] = GetEventId<Event> (n.Conversation_, EntriesMgr_);
		e.Additional_ [AN::EF::VisualPath] = QStringList { n.Conversation_.GetEntryName () };
		e.Additional_ [AN::EF::WindowIndex] = GetWindowOf (TabsMgr_, n.Conversation_);

		Util::Visit (n.Count_,
				[&] (EntryEvent::TotalCount total) { e.Additional_ [AN::EF::Count] = total.Count_; },
				[&] (EntryEvent::Delta delta) { e.Additional_ [AN::EF::DeltaCount] = delta.Delta_; });

		e.Additional_ [AN::Field::IMChatIsActive] = TabsMgr_.IsAttendedChat (&n.Conversation_);
		e.Additional_ [AN::Field::IMChatIsOpen] = static_cast<bool> (TabsMgr_.GetChatTab (convId));
		e.Additional_ [AN::Field::IMChatHasBeenOpened] = TabsMgr_.HasChatBeenOpened (convId);

		if (data.Message_)
			e.Additional_ [Fields::Msg] = data.Message_->GetPlainText ();

		e.Additional_.insert (SourceFields (n.Actor_));
		if (const auto room = RoomOf (n.Actor_))
			e.Additional_.insert (RoomFields (*room));

		const auto srcId = n.Actor_.GetGlobalStrongestId ();
		const auto& avatarGetter = [srcId, &avatars = *AvatarsMgr_] { return avatars.GetAvatarImage (srcId, IAvatarsManager::NotificationSize); };
		e.Additional_ [EF::NotificationPixmap] = QVariant::fromValue<Util::LazyNotificationPixmap_t> (avatarGetter);

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}

	namespace
	{
		Util::RichTextString GetStatusChangeText (const ICLEntry *entry,
				const EntryStatus& entrySt, const QString& variant, QString status)
		{
			if (!entrySt.StatusString_.isEmpty ())
				status += " (" + entrySt.StatusString_ + ")";

			const auto& name = entry->GetEntryName ();
			const auto parent = entry->GetParentCLEntry ();
			if (!variant.isEmpty () || !parent)
				return Util::PlainTextString { NotificationsManager::tr ("%1 is now %2.") }
						.Arg (Util::Name (variant.isEmpty () ? name : name + '/' + variant), Util::PlainTextString { status });
			return Util::PlainTextString { NotificationsManager::tr ("%1 in room %2 is now %3.") }
					.Arg (Util::Name (name), Util::Name (parent->GetEntryName ()), Util::PlainTextString { status });
		}
	}

	void NotificationsManager::HandleStatusChanged (ICLEntry *entry,
			const EntryStatus& entrySt, const QString& variant)
	{
		const auto acc = entry->GetParentAccount ();
		if (!LastAccountStatusChange_.contains (acc) ||
				LastAccountStatusChange_ [acc].secsTo (QDateTime::currentDateTime ()) < 5)
			return;

		const auto extAcc = qobject_cast<IExtSelfInfoAccount*> (entry->GetParentAccount ()->GetQObject ());
		if (extAcc &&
				extAcc->GetSelfContact () == entry->GetQObject ())
			return;

		const auto& text = GetStatusChangeText (entry, entrySt, variant, StateToString (entrySt.State_));

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMStatusChange;
		e.Additional_ [AN::EF::Count] = 1;
		e.Additional_ [Fields::Msg] = entrySt.StatusString_;
		e.Additional_ [Fields::NewStatus] = StateToId (entrySt.State_);

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *entry, .EventId_ = "StatusChangeEvent"_qs });
	}


	void NotificationsManager::handleClearUnreadMsgCount (QObject *entryObj)
	{
		const auto entry = qobject_cast<ICLEntry*> (entryObj);
		UnreadCounts_.remove (entry);

		const auto& entryId = entry->GetEntryId ();

		EntityMgr_.HandleEntity (Util::MakeANCancel ("org.LeechCraft.Azoth",
				"org.LC.Plugins.Azoth.IncomingMessageFrom/" + entryId));
		EntityMgr_.HandleEntity (Util::MakeANCancel ("org.LeechCraft.Azoth",
				"org.LC.Plugins.Azoth.AttentionDrawnBy/" + entryId));
	}

	namespace
	{
		Util::RichTextString GetTuneHRText (ICLEntry *entry, const Media::AudioInfo& info)
		{
			const auto& entryName = entry->GetEntryName ();
			return !info.Title_.isEmpty () ?
					Util::PlainTextString { NotificationsManager::tr ("%1 is now listening to %2 by %3.") }
							.Arg (Util::Name (entryName), Util::Name (info.Title_), Util::Name (info.Artist_)) :
					Util::PlainTextString { NotificationsManager::tr ("%1 stopped listening to music.") }
							.Arg (Util::Name (entryName));
		}
	}

	void NotificationsManager::handleTuneChanged (const QString& variant)
	{
		const auto entry = qobject_cast<ICLEntry*> (sender ());

		const auto& info = qobject_cast<IHaveContactTune*> (sender ())->GetUserTune (variant);
		const auto& text = GetTuneHRText (entry, info);

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMEventTuneChange;
		e.Additional_ [AN::EF::Count] = 1;

		e.Additional_ [AN::Field::MediaArtist] = info.Artist_;
		e.Additional_ [AN::Field::MediaAlbum] = info.Album_;
		e.Additional_ [AN::Field::MediaPlayerURL] = info.Other_ ["URL"];
		e.Additional_ [AN::Field::MediaTitle] = info.Title_;
		e.Additional_ [AN::Field::MediaLength] = info.Length_;

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *entry, .EventId_ = "TuneChangeEvent"_qs });
	}

	namespace
	{
		Util::RichTextString GetActivityHRText (ICLEntry *entry, const ActivityInfo& info)
		{
			const auto& entryName = entry->GetEntryName ();
			if (info.General_.isEmpty ())
				return Util::PlainTextString { NotificationsManager::tr ("%1 is not doing anything anymore.") }
						.Arg (Util::Name (entryName));

			if (info.Specific_.isEmpty ())
				return Util::PlainTextString { NotificationsManager::tr ("%1 is now %2.") }
						.Arg (Util::Name (entryName), Util::PlainTextString { ActivityDialog::ToHumanReadable (info.General_) });

			return Util::PlainTextString { NotificationsManager::tr ("%1 is now %2 (in particular, %3).") }
					.Arg (Util::Name (entryName),
							Util::PlainTextString { ActivityDialog::ToHumanReadable (info.General_) },
							Util::PlainTextString { ActivityDialog::ToHumanReadable (info.Specific_) });
		}
	}

	void NotificationsManager::handleActivityChanged (const QString& variant)
	{
		const auto entry = qobject_cast<ICLEntry*> (sender ());
		const auto ihca = qobject_cast<IHaveContactActivity*> (sender ());
		const auto& info = ihca->GetUserActivity (variant);
		const auto& text = GetActivityHRText (entry, info);

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMEventActivityChange;
		e.Additional_ [AN::EF::Count] = 1;

		e.Additional_ [AN::Field::IMActivityGeneral] = info.General_;
		e.Additional_ [AN::Field::IMActivitySpecific] = info.Specific_;
		e.Additional_ [AN::Field::IMActivityText] = info.Text_;

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *entry, .EventId_ = "ActivityChangeEvent"_qs });
	}

	namespace
	{
		Util::RichTextString GetMoodHRText (ICLEntry *entry, const MoodInfo& info)
		{
			const auto& entryName = entry->GetEntryName ();
			if (info.Mood_.isEmpty ())
				return Util::PlainTextString { NotificationsManager::tr ("%1 is not in any particular mood anymore.") }
						.Arg (Util::Name (entryName));

			return Util::PlainTextString { NotificationsManager::tr ("%1 is now %2.") }
					.Arg (Util::Name (entryName), Util::PlainTextString { MoodDialog::ToHumanReadable (info.Mood_) });
		}
	}

	void NotificationsManager::handleMoodChanged (const QString& variant)
	{
		const auto entry = qobject_cast<ICLEntry*> (sender ());
		const auto& info = qobject_cast<IHaveContactMood*> (sender ())->GetUserMood (variant);
		const auto& text = GetMoodHRText (entry, info);

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMEventMoodChange;
		e.Additional_ [AN::EF::Count] = 1;

		e.Additional_ [AN::Field::IMMoodGeneral] = info.Mood_;
		e.Additional_ [AN::Field::IMMoodText] = info.Text_;

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *entry, .EventId_ = "MoodChangeEvent"_qs });
	}

	namespace
	{
		struct GeolocationInfo
		{
			bool IsValid_;
			double Lon_;
			double Lat_;

			QString Country_;
			QString Locality_;
		};

		Util::RichTextString GetHRLocationText (ICLEntry *entry, const GeolocationInfo& info)
		{
			const auto& entryName = entry->GetEntryName ();
			if (!info.IsValid_)
				return Util::PlainTextString { NotificationsManager::tr ("%1's location is not known.") }
						.Arg (Util::Name (entryName));

			const bool hasCountry = !info.Country_.isEmpty ();
			const bool hasLocality = !info.Locality_.isEmpty ();
			if (hasCountry && hasLocality)
				return Util::PlainTextString { NotificationsManager::tr ("%1 is now in %2 (%3).") }
						.Arg (Util::Name (entryName),
								Util::PlainTextString { info.Locality_ },
								Util::PlainTextString { info.Country_ });

			if (hasCountry || hasLocality)
				return Util::PlainTextString { NotificationsManager::tr ("%1 is now in %2.") }
						.Arg (Util::Name (entryName), Util::PlainTextString { hasCountry ? info.Country_ : info.Locality_ });

			return Util::PlainTextString { NotificationsManager::tr ("%1's location updated.") }
					.Arg (Util::Name (entryName));
		}
	}

	void NotificationsManager::handleLocationChanged (const QString& variant)
	{
		const auto entry = qobject_cast<ICLEntry*> (sender ());
		const auto acc = entry->GetParentAccount ();
		const auto isg = qobject_cast<ISupportGeolocation*> (acc->GetQObject ());
		if (!isg)
		{
			qWarning () << Q_FUNC_INFO
					<< "account"
					<< acc->GetQObject ()
					<< "does not implement ISupportGeolocation";
			return;
		}

		const auto& infoMap = isg->GetUserGeolocationInfo (sender (), variant);
		const auto& info = [&infoMap]
			{
				bool lonOk = false;
				bool latOk = false;

				GeolocationInfo info
				{
					true,
					infoMap ["lon"].toDouble (&lonOk),
					infoMap ["lat"].toDouble (&latOk),
					infoMap ["country"].toString (),
					infoMap ["locality"].toString ()
				};
				info.IsValid_ = lonOk && latOk;
				return info;
			} ();

		const auto& text = GetHRLocationText (entry, info);

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMEventLocationChange;
		e.Additional_ [AN::EF::Count] = 1;

		e.Additional_ [AN::Field::IMLocationLongitude] = info.Lon_;
		e.Additional_ [AN::Field::IMLocationLatitude] = info.Lat_;

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = *entry, .EventId_ = "LocationChangeEvent"_qs });
	}

	void NotificationsManager::handleAttentionDrawn (const QString& text, const QString&)
	{
		auto& entry = qobject_ref_cast<ICLEntry> (*sender ());

		const auto& name = Util::Name (entry.GetEntryName ());
		const auto& str = text.isEmpty () ?
				Util::PlainTextString { tr ("%1 requests your attention.") }.Arg (name) :
				Util::PlainTextString { tr ("%1 requests your attention: %2.") }
						.Arg (name, Util::PlainTextString { text });

		auto e = Util::MakeNotification (EventTitle, str, Priority::Info);
		e.Additional_ [AN::EF::DeltaCount] = 1;
		e.Additional_ [AN::EF::EventType] = AN::TypeIMAttention;
		e.Additional_ [Fields::Msg] = text;

		const auto nh = new Util::NotificationActionHandler { e };
		nh->AddFunction (tr ("Open chat"), [&] { TabsMgr_.OpenChat (entry, true); });
		nh->AddDependentObject (entry.GetQObject ());

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = entry, .EventId_ = "AttentionDrawnBy"_qs });
	}
}
}
