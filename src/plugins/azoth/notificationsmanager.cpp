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
#include "interfaces/azoth/isupportmood.h"
#include "interfaces/azoth/isupportactivity.h"
#include "interfaces/azoth/ihavecontacttune.h"
#include "interfaces/azoth/ihavecontactmood.h"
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
			AN::TypeIMEventMoodChange,
			AN::TypeIMEventActivityChange,
			AN::TypeIMEventLocationChange,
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
			QString Name (const ICLEntry& e) { return e.GetEntryName ().GetPlainText (); }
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

	namespace
	{
		template<Notifications::KnownEvent Event>
		QVariantMap EventFields (const Event&)
		{
			return {};
		}

		QVariantMap EventFields (const Notifications::PepChange<LocationInfo>& change)
		{
			return Util::Visit (change,
					[] (const Notifications::PepClear<LocationInfo>&) { return QVariantMap {}; },
					[] (const Notifications::PepUpdate<LocationInfo>& update)
					{
						const auto& location = update.Info_;

						QVariantMap result;
						if (location.Longitude_ && location.Latitude_)
						{
							result.insert (AN::Field::IMLocationLongitude, *location.Longitude_);
							result.insert (AN::Field::IMLocationLatitude, *location.Latitude_);
						}
						if (!location.Country_.IsEmpty ())
							result.insert (AN::Field::IMLocationCountry, location.Country_.GetPlainText ());
						if (!location.Locality_.IsEmpty ())
							result.insert (AN::Field::IMLocationLocality, location.Locality_.GetPlainText ());
						return result;
					});
		}

		QVariantMap EventFields (const Notifications::StatusChange& change)
		{
			return { { Fields::NewStatus, StateToId (change.State_) } };
		}

		QVariantMap EventFields (const Notifications::PepChange<ActivityInfo>& change)
		{
			const auto activity = Util::Visit (change,
					[] (const Notifications::PepClear<ActivityInfo>&) { return ActivityInfo {}; },
					[] (const Notifications::PepUpdate<ActivityInfo>& update) { return update.Info_; });
			return
			{
				{ AN::Field::IMActivityGeneral, activity.General_ },
				{ AN::Field::IMActivitySpecific, activity.Specific_ },
			};
		}
	}

	NotificationsManager::NotificationsManager (AvatarsManager *am,
			const AccountsManager& accounts,
			const EntriesManager& entries,
			ChatTabsManager& tabs,
			QObject *parent)
	: QObject { parent }
	, EntityMgr_ { *GetProxyHolder ()->GetEntityManager () }
	, AvatarsMgr_ { am }
	, EntriesMgr_ { entries }
	, TabsMgr_ { tabs }
	{
		accounts.OnEachAccount (*this, std::bind_front (&NotificationsManager::AddAccount, this));

		connect (&entries,
				&EntriesManager::stableIdShadowed,
				this,
				&NotificationsManager::CancelAll);
	}

	namespace
	{
		const auto EventTitle = "Azoth"_pts;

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
	}

	void NotificationsManager::AddCLEntry (QObject *entryObj)
	{
		auto& entry = qobject_ref_cast<ICLEntry> (entryObj);

		if (const auto ihct = qobject_cast<IHaveContactTune*> (entryObj))
			connect (&ihct->GetContactTuneEmitter (),
					&Emitters::ContactTune::tuneChanged,
					this,
					[this, &entry] (const std::optional<Media::AudioInfo>& tune)
					{
						if (IsOnline (entry.GetStatus ().State_))
							HandleTuneChanged (entry, tune.value_or ({}));
					});

		if (const auto ihcm = qobject_cast<IHaveContactMood*> (entryObj))
			connect (&ihcm->GetContactMoodEmitter (),
					&Emitters::ContactMood::moodChanged,
					this,
					[this, &entry] (const std::optional<MoodInfo>& mood)
					{
						if (IsOnline (entry.GetStatus ().State_))
							HandleMoodChanged (entry, mood.value_or ({}));
					});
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
		const auto& ruleName = Util::PlainTextString { tr ("Notify when %1 changes state") }
				.Arg (FormatNameWithAddress (entry));
		const auto& e = Util::MakeANRule (ruleName,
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
		const auto& ruleName = Util::PlainTextString { tr ("Notify when %1 becomes online") }
				.Arg (FormatNameWithAddress (entry));
		const auto& e = Util::MakeANRule (ruleName,
				"org.LeechCraft.Azoth",
				AN::CatIM,
				{ AN::TypeIMStatusChange },
				AN::NotifyPersistent | AN::NotifyTransient | AN::NotifySingleShot,
				false,
				WithEntryIdent (entry, { { Fields::NewStatus, AN::StringValueMatcher { StateToId (SOnline) } } }));
		EntityMgr_.HandleEntity (e);
	}

	void NotificationsManager::CreateParticipantEnterRule (const IMUCEntry& mucEntry, const Util::PlainTextString& nick)
	{
		const auto& mucCLEntry = mucEntry.AsCLEntry ();
		const auto& ruleName = Util::PlainTextString { tr ("Notify when %1 joins %2") }
				.Arg (nick, FormatNameWithAddress (mucCLEntry));
		const auto& e = Util::MakeANRule (ruleName,
				"org.LeechCraft.Azoth",
				AN::CatIM,
				{ AN::TypeIMStatusChange },
				AN::NotifyPersistent | AN::NotifyTransient | AN::NotifySingleShot,
				false,
				{
					{ Fields::SourceName, AN::StringValueMatcher { nick.GetPlainText () } },
					MatcherFor (Source::AccountId, mucCLEntry),
					MatcherFor (Room::HumanReadableAddress, mucCLEntry),
				});
		EntityMgr_.HandleEntity (e);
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
		Util::PlainTextString MessagefulTitle_;
		Util::RichTextString MessagefulContent_;

		Util::PlainTextString MessagelessTitle_;
		Util::RichTextString MessagelessContent_;
	};

	struct NotificationsManager::PreparedData
	{
		Util::PlainTextString Title_ = EventTitle;
		Util::RichTextString Body_;
		Util::PlainTextString Message_;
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

		QString AnTypeOf (const Notifications::IncomingMessage& event)
		{
			using enum Notifications::IncomingMessage::Kind;
			return Util::MakeEnumArray ({
					std::pair { Chat, AN::TypeIMIncMsg },
					std::pair { Muc, AN::TypeIMMUCMsg },
					std::pair { MucHighlight, AN::TypeIMMUCHighlight },
				}) [event.Kind_];
		}
		QString AnTypeOf (const Notifications::AuthRequest&) { return AN::TypeIMSubscrRequest; }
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
		QString AnTypeOf (const Notifications::AttentionRequest&) { return AN::TypeIMAttention; }
		QString AnTypeOf (const Notifications::StatusChange&) { return AN::TypeIMStatusChange; }
		QString AnTypeOf (const Notifications::PepChange<ActivityInfo>&) { return AN::TypeIMEventActivityChange; }
		QString AnTypeOf (const Notifications::PepChange<LocationInfo>&) { return AN::TypeIMEventLocationChange; }
		QString AnTypeOf (const Notifications::Typing&) { return AN::TypeIMTyping; }

		template<Notifications::KnownEvent Event>
		QString AnTypeOf (const Event&) = delete ("Don't forget to overload AnTypeOf for this event");

		const auto SenderId = "org.LeechCraft.Azoth"_qba;

		template<typename>
		struct MustSpecialize_EventId_For;

		template<typename T>
		inline constexpr MustSpecialize_EventId_For<T> EventId {};

		template<> inline const QString EventId<Notifications::IncomingMessage> = "org.LC.Azoth.IncomingMessage";
		template<> inline const QString EventId<Notifications::AuthRequest> = "org.LC.Azoth.AuthRequest";
		template<> inline const QString EventId<Notifications::TheirSubscription> = "org.LC.Azoth.TheirSubscription";
		template<> inline const QString EventId<Notifications::OurSubscription> = "org.LC.Azoth.OurSubscription";
		template<> inline const QString EventId<Notifications::AttentionRequest> = "org.LC.Azoth.AttentionRequest";
		template<> inline const QString EventId<Notifications::StatusChange> = "org.LC.Azoth.StatusChange";
		template<> inline const QString EventId<Notifications::PepChange<ActivityInfo>> = "org.LC.Azoth.ActivityChange";
		template<> inline const QString EventId<Notifications::PepChange<LocationInfo>> = "org.LC.Azoth.LocationChange";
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

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::IncomingMessage& event)
	{
		const auto& actorName = event.Actor_.GetEntryName ();
		const auto& message = event.Message_;

		using enum Notifications::IncomingMessage::Kind;
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.Actor_ = event.Actor_,
					.Actions_ = { { tr ("Open chat"), [&] { TabsMgr_.OpenChat (conversation, true); } } },
					.Count_ = EntryEvent::Delta { 1 },
					.IsAdvanced_ = event.Kind_ == Muc,
				},
				{
					.MessagefulTitle_ = Util::MakeEnumArray ({
							std::pair { Chat, actorName },
							std::pair { Muc, conversation.GetEntryName () },
							std::pair { MucHighlight, conversation.GetEntryName () },
						}) [event.Kind_],
					.MessagefulContent_ = Util::RichTextString { Util::MakeEnumArray ({
							std::pair { Chat, message },
							std::pair { Muc, "%1: %2"_pts.Arg (actorName, message) },
							std::pair { MucHighlight, Util::PlainTextString { tr ("%1 (highlight): %2") }.Arg (actorName, message) },
						}) [event.Kind_] },

					.MessagelessTitle_ = EventTitle,
					.MessagelessContent_ = Util::MakeEnumArray ({
							std::pair { Chat, Util::PlainTextString { tr ("%1 sent you a message.") }.Arg (actorName) },
							std::pair { Muc, Util::PlainTextString { tr ("%1 sent a message in %2.") }.Arg (actorName, conversation.GetEntryName ()) },
							std::pair { MucHighlight, Util::PlainTextString { tr ("%1 highlighted you in %2.") }.Arg (actorName, conversation.GetEntryName ()) },
						}) [event.Kind_],
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::AuthRequest& event)
	{
		const Util::PlainTextString pattern { tr ("%1 requested subscription") };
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
					.MessagefulTitle_ = pattern.Arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = Util::PlainTextString { tr ("Authorization request") },
					.MessagelessContent_ = pattern.Arg (FormatNameWithAddress (conversation)),
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::TheirSubscription& event)
	{
		using enum Notifications::TheirSubscription::Kind;
		const auto pattern = Util::MakeEnumArray ({
				std::pair { Subscribed, Util::PlainTextString { tr ("%1 subscribed to us") } },
				std::pair { Unsubscribed, Util::PlainTextString { tr ("%1 unsubscribed from us") } },
			}) [event.Kind_];
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.Arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = Util::PlainTextString { tr ("Subscription change") },
					.MessagelessContent_ = pattern.Arg (FormatNameWithAddress (conversation)),
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::OurSubscription& event)
	{
		using enum Notifications::OurSubscription::Kind;
		const auto pattern = Util::MakeEnumArray ({
				std::pair { Granted, Util::PlainTextString { tr ("%1 granted subscription") } },
				std::pair { Cancelled, Util::PlainTextString { tr ("%1 cancelled our subscription") } },
			}) [event.Kind_];
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.Arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = Util::PlainTextString { tr ("Subscription change") },
					.MessagelessContent_ = pattern.Arg (FormatNameWithAddress (conversation)),
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::StatusChange& event)
	{
		const auto& name = event.Variant_.isEmpty () ?
				conversation.GetEntryName () :
				conversation.GetEntryName () + '/' + Util::PlainTextString { event.Variant_ };
		const auto& status = Util::PlainTextString { StateToString (event.State_) };
		const auto shortString = Util::PlainTextString { tr ("%1 is now %2") }.Arg (name, status);

		std::optional<Util::PlainTextString> fullString;
		if (conversation.GetEntryType () == ICLEntry::EntryType::PrivateChat)
		{
			const auto& parentName = conversation.GetParentCLEntry ()->GetEntryName ();
			fullString = Util::PlainTextString { tr ("%1 in %2 is now %3") }.Arg (name, parentName, status);
		}

		SendNotification (event,
				{
					.Conversation_ = conversation,
					.IsAdvanced_ = true,
				},
				{
					.MessagefulTitle_ = shortString,
					.MessagefulContent_ = Util::UnlinesMaybe ({ fullString, event.Message_ }),

					.MessagelessTitle_ = EventTitle,
					.MessagelessContent_ = fullString ? *fullString : shortString,
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::PepChange<ActivityInfo>& event)
	{
		const auto& name = conversation.GetEntryName ();
		const EntryEvent ee { .Conversation_ = conversation, .IsAdvanced_ = true };

		Util::Visit (event,
				[&] (const Notifications::PepClear<ActivityInfo>&)
				{
					SendNotification (event, ee,
							{
								.Body_ = Util::PlainTextString { tr ("%1 is not doing anything anymore.") }.Arg (name),
								.Message_ = {},
							});
				},
				[&] (const Notifications::PepUpdate<ActivityInfo>& update)
				{
					const auto& generalStr = ActivityDialog::ToHumanReadable (update.Info_.General_);
					const auto& specificStr = ActivityDialog::ToHumanReadable (update.Info_.Specific_);
					const auto& shortString = update.Info_.Specific_.isEmpty () ?
							Util::PlainTextString { tr ("%1 is now %2") }.Arg (name, generalStr) :
							Util::PlainTextString { tr ("%1 is now %2 (%3)") }.Arg (name, generalStr, specificStr);
					SendNotification (event, ee,
							{
								.MessagefulTitle_ = shortString,
								.MessagefulContent_ = update.Info_.Text_,

								.MessagelessTitle_ = EventTitle,
								.MessagelessContent_ = shortString,
							});
				});
	}

	namespace
	{
		std::optional<Util::PlainTextString> GetHumanReadableLocation (const LocationInfo& location)
		{
			QList parts { location.Description_, location.Locality_, location.Region_, location.Country_ };
			parts.removeAll ({});
			if (parts.isEmpty ())
				return {};

			const auto& unwrapped = Util::Map (parts, &Util::PlainTextString::GetPlainText);
			return Util::PlainTextString { unwrapped.join (u", "_qsv) };
		}
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::PepChange<LocationInfo>& event)
	{
		const auto name = conversation.GetEntryName ();
		const EntryEvent ee { .Conversation_ = conversation, .IsAdvanced_ = true };

		Util::Visit (event,
				[&] (const Notifications::PepClear<LocationInfo>&)
				{
					SendNotification (event, ee,
							{
								.Body_ = Util::PlainTextString { tr ("%1 is not sharing location anymore.") }.Arg (name),
								.Message_ = {},
							});
				},
				[&] (const Notifications::PepUpdate<LocationInfo>& update)
				{
					const auto& heading = Util::PlainTextString { tr ("Location update from %1") }.Arg (name);
					const auto& place = GetHumanReadableLocation (update.Info_);
					SendNotification (event, ee,
							{
								.MessagefulTitle_ = heading,
								.MessagefulContent_ = Util::UnlinesMaybe ({ place, update.Info_.Text_ }),

								.MessagelessTitle_ = EventTitle,
								.MessagelessContent_ = Util::UnlinesMaybe ({ heading, place }),
							});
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
					.Body_ = Util::PlainTextString { tr ("%1 started composing a message to you.") }.Arg (conversation.GetEntryName ()),
					.Message_ = {},
				});
	}

	void NotificationsManager::Notify (ICLEntry& conversation, const Notifications::AttentionRequest& event)
	{
		const auto pattern = Util::PlainTextString { tr ("%1 has requested your attention") };

		const auto openAction = [&] { TabsMgr_.OpenChat (conversation, true); };
		SendNotification (event,
				{
					.Conversation_ = conversation,
					.Actions_ = { { tr ("Open chat"), openAction } },
					.Count_ = EntryEvent::Delta { 1 },
					.IsAdvanced_ = false,
				},
				{
					.MessagefulTitle_ = pattern.Arg (conversation.GetEntryName ()),
					.MessagefulContent_ = event.Message_,

					.MessagelessTitle_ = EventTitle,
					.MessagelessContent_ = pattern.Arg (FormatNameWithAddress (conversation)),
				});
	}

	namespace
	{
		template<Notifications::KnownEvent Event>
			requires requires (Event event) { { event.Message_ }; }
		Util::PlainTextString GetMessage (const Event& event)
		{
			return event.Message_;
		}

		template<Notifications::KnownEvent Event>
		Util::PlainTextString GetMessage (const Event&) = delete ("Overload GetMessage for this event type");

		template<typename T>
			requires requires (T info) { info.Text_; }
		Util::PlainTextString GetMessage (const Notifications::PepChange<T>& event)
		{
			return Util::Visit (event,
					[] (const Notifications::PepClear<T>&) { return Util::PlainTextString {}; },
					[] (const Notifications::PepUpdate<T>& update) { return update.Info_.Text_; });
		}
	}

	template<Notifications::KnownEvent Event>
	void NotificationsManager::SendNotification (const Event& event, const EntryEvent& n, const MessageData& msg)
	{
		const auto showMsg = XmlSettingsManager::Instance ().property ("ShowMsgInNotifications").toBool ();
		const auto& message = GetMessage (event);
		const auto hasMessage = showMsg && !message.IsEmpty ();
		SendNotification (event, n,
				{
					.Title_ = hasMessage ? msg.MessagefulTitle_ : msg.MessagelessTitle_,
					.Body_ = hasMessage ? msg.MessagefulContent_ : msg.MessagelessContent_,
					.Message_ = message,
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
		e.Additional_ [AN::EF::VisualPath] = QStringList { n.Conversation_.GetEntryName ().UnsafeUnwrap () };
		e.Additional_ [AN::EF::WindowIndex] = GetWindowOf (TabsMgr_, n.Conversation_);

		Util::Visit (n.Count_,
				[&] (EntryEvent::TotalCount total) { e.Additional_ [AN::EF::Count] = total.Count_; },
				[&] (EntryEvent::Delta delta) { e.Additional_ [AN::EF::DeltaCount] = delta.Delta_; });

		e.Additional_ [AN::Field::IMChatIsAttended] = TabsMgr_.IsAttendedChat (&n.Conversation_);
		e.Additional_ [AN::Field::IMChatIsCurrent] = TabsMgr_.IsCurrentChat (convId);
		e.Additional_ [AN::Field::IMChatIsOpen] = static_cast<bool> (TabsMgr_.GetChatTab (convId));
		e.Additional_ [AN::Field::IMChatHasBeenOpened] = TabsMgr_.HasChatBeenOpened (convId);
		e.Additional_ [Fields::Msg] = data.Message_.GetPlainText ();

		e.Additional_.insert (SourceFields (n.Actor_));
		if (const auto room = RoomOf (n.Actor_))
			e.Additional_.insert (RoomFields (*room));

		e.Additional_.insert (EventFields (event));

		const auto srcId = n.Actor_.GetGlobalStrongestId ();
		const auto& avatarGetter = [srcId, &avatars = *AvatarsMgr_] { return avatars.GetAvatarImage (srcId, IAvatarsManager::NotificationSize); };
		e.Additional_ [EF::NotificationPixmap] = QVariant::fromValue<Util::LazyNotificationPixmap_t> (avatarGetter);

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}

	namespace
	{
		Util::RichTextString GetTuneHRText (const ICLEntry& entry, const Media::AudioInfo& info)
		{
			const auto& entryName = entry.GetEntryName ();
			return !info.Title_.isEmpty () ?
					Util::PlainTextString { NotificationsManager::tr ("%1 is now listening to %2 by %3.") }
							.Arg (Util::Name (entryName), Util::Name (info.Title_), Util::Name (info.Artist_)) :
					Util::PlainTextString { NotificationsManager::tr ("%1 stopped listening to music.") }
							.Arg (Util::Name (entryName));
		}
	}

	void NotificationsManager::HandleTuneChanged (ICLEntry& entry, const Media::AudioInfo& info)
	{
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

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = entry, .EventId_ = "TuneChangeEvent"_qs });
	}

	namespace
	{
		Util::RichTextString GetMoodHRText (const ICLEntry& entry, const MoodInfo& info)
		{
			const auto& entryName = entry.GetEntryName ();
			if (info.Mood_.isEmpty ())
				return Util::PlainTextString { NotificationsManager::tr ("%1 is not in any particular mood anymore.") }
						.Arg (Util::Name (entryName));

			return Util::PlainTextString { NotificationsManager::tr ("%1 is now %2.") }
					.Arg (Util::Name (entryName), MoodDialog::ToHumanReadable (info.Mood_));
		}
	}

	void NotificationsManager::HandleMoodChanged (ICLEntry& entry, const MoodInfo& info)
	{
		const auto& text = GetMoodHRText (entry, info);

		auto e = Util::MakeNotification (EventTitle, text, Priority::Info);
		e.Mime_ += "+advanced";

		e.Additional_ [AN::EF::EventType] = AN::TypeIMEventMoodChange;
		e.Additional_ [AN::EF::Count] = 1;

		e.Additional_ [AN::Field::IMMoodGeneral] = info.Mood_;
		e.Additional_ [Fields::Msg] = info.Text_.GetPlainText ();

		BuildAndSendNotification (e, { .Avatars_ = *AvatarsMgr_, .Conversation_ = entry, .EventId_ = "MoodChangeEvent"_qs });
	}

	template void NotificationsManager::Cancel<Notifications::IncomingMessage> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::AuthRequest> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::TheirSubscription> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::OurSubscription> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::AttentionRequest> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::StatusChange> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::PepChange<ActivityInfo>> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::PepChange<LocationInfo>> (const ICLEntry&);
	template void NotificationsManager::Cancel<Notifications::Typing> (const ICLEntry&);
}
}
