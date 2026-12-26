/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "cltooltipmanager.h"
#include <QTextDocument>
#include <QUrlQuery>
#include <util/util.h>
#include <util/sll/prelude.h>
#include <util/sll/qtutil.h>
#include <util/sll/visitor.h>
#include <util/xpc/defaulthookproxy.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/iiconthememanager.h>
#include <interfaces/media/audiostructs.h>
#include <interfaces/azoth/iclentry.h>
#include <interfaces/azoth/imucperms.h>
#include <interfaces/azoth/iproxyobject.h>
#include "interfaces/azoth/ihaveattention.h"
#include "interfaces/azoth/ihaveentitytime.h"
#include "interfaces/azoth/ihavecontacttune.h"
#include "interfaces/azoth/ihavecontactmood.h"
#include "interfaces/azoth/ihavecontactactivity.h"
#include "interfaces/azoth/ihavecontactlocation.h"
#include "interfaces/azoth/moodinfo.h"
#include "interfaces/azoth/activityinfo.h"
#include "interfaces/azoth/locationinfo.h"
#include "util/azoth/entryidops.h"
#include "util/azoth/util.h"
#include "components/dialogs/activitydialog.h"
#include "components/dialogs/mooddialog.h"
#include "core.h"
#include "resourcesmanager.h"
#include "avatarsmanager.h"
#include "xmlsettingsmanager.h"

namespace LC
{
namespace Azoth
{
	namespace
	{
		QUrl GetAvatarUrl (const ICLEntry& entry, const std::optional<QImage>& cached)
		{
			QUrl url;
			url.setScheme ("azoth"_qs);
			url.setHost ("tooltip.avatar"_qs);
			url.setPath ('/' + SerializeString (entry.GetGlobalStrongestId ()), QUrl::DecodedMode);

			if (cached)
			{
				QUrlQuery query;
				query.addQueryItem ("cache", QString::number (cached->cacheKey ()));
				url.setQuery (query);
			}

			return url;
		}

		constexpr auto PxSize = 16;
		const auto PxSizeStr = QString::number (PxSize);

		struct Avatar { GlobalStrongestId Id_; };
		struct ThemeIcon { QString Name_; };

		using Resource = std::variant<Avatar, ThemeIcon>;

		std::optional<Resource> GetIdFromUrl (const QUrl& url)
		{
			if (url.scheme () == "theme"_qs)
				return ThemeIcon { url.path (QUrl::FullyDecoded).mid (1) };

			if (url.scheme () == "azoth"_qs && url.host () == "tooltip.avatar"_qs)
			{
				const auto id = Deserialize<GlobalStrongestId> (url.path (QUrl::FullyDecoded).mid (1));
				return id ? std::optional<Avatar> { *id } : std::nullopt;
			}

			qWarning () << "unknown url" << url;
			return {};
		}
	}

	CLTooltipManager::CLTooltipManager (AvatarsManager& am)
	: Avatars_ { am }
	{
		auto prevProv = QTextDocument::defaultResourceProvider ();
		QTextDocument::setDefaultResourceProvider ([this, guard = QPointer { this }, prevProv] (const QUrl& url) -> QVariant
		{
			const auto resource = GetIdFromUrl (url);
			if (!guard || !resource)
				return prevProv ? prevProv (url) : QVariant {};

			return Util::Visit (*resource,
					[&] (const ThemeIcon& icon)
					{
						return GetProxyHolder ()->GetIconThemeManager ()->GetIcon (icon.Name_).pixmap (PxSize, PxSize).toImage ();
					},
					[&] (const Avatar& avatar)
					{
						const auto size = XmlSettingsManager::Instance ().property ("CLAvatarsSize").toInt ();
						auto img = Util::Visit (Avatars_.GetAvatarImageNow (avatar.Id_, IAvatarsManager::Scaled { size }),
								[] (const std::optional<QImage>& img) { return img.value_or ({}); },
								[&] (const Util::ContextTask<std::optional<QImage>>& task)
								{
									[=, this] (this auto) -> Util::ContextTask<void>
									{
										co_await Util::AddContext { CoroContext_ };
										if (co_await task)
											emit redisplayTooltip (avatar.Id_);
									} ();
									return QImage {};
								});
						if (img.isNull ())
							img = ResourcesManager::Instance ().GetDefaultAvatar (size);
						return img;
					});
		});
	}

	namespace
	{
		QString Status2Str (const EntryStatus& status)
		{
			auto result = "<table><tr><td valign='middle'>" + StateToString (status.State_);
			const QString& statusString = status.StatusString_.GetPlainText ().toHtmlEscaped ();
			if (!statusString.isEmpty ())
				result += " (" + statusString + ")";

			const auto& icon = ResourcesManager::Instance ().GetIconForState (status.State_);
			const auto& data = Util::GetAsBase64Src (icon.pixmap (16, 16).toImage ());
			result += "&nbsp;&nbsp;&nbsp;</td><td><img src='" + data + "' /></td></tr></table>";

			return result;
		}
	}

	void CLTooltipManager::AddEntry (ICLEntry *entry)
	{
		const auto redisplay = [this, entry] { RedisplayTooltip (entry); };

		auto& emitter = entry->GetCLEntryEmitter ();
		connect (&emitter,
				&Emitters::CLEntry::statusChanged,
				this,
				redisplay);
		connect (&emitter,
				&Emitters::CLEntry::availableVariantsChanged,
				this,
				redisplay);
		connect (&emitter,
				&Emitters::CLEntry::entryGenerallyChanged,
				this,
				redisplay);
		connect (&emitter,
				&Emitters::CLEntry::nameChanged,
				this,
				redisplay);
		connect (&emitter,
				&Emitters::CLEntry::groupsChanged,
				this,
				redisplay);

		const auto entryObj = entry->GetQObject ();

		if (const auto perms = qobject_cast<IMUCPerms*> (entryObj))
			connect (&perms->GetMUCPermsEmitter (),
					&Emitters::MUCPerms::permsChanged,
					this,
					[this] (const MucEvents::ParticipantPermsChange& event) { RedisplayTooltip (&event.Participant_); });

		if (const auto iha = qobject_cast<IHaveAttention*> (entryObj))
			connect (&iha->GetAttentionEmitter (),
					&Emitters::Attention::attentionDrawn,
					this,
					redisplay);

		if (const auto ihcl = qobject_cast<IHaveContactLocation*> (entryObj))
			connect (&ihcl->GetContactLocationEmitter (),
					&Emitters::ContactLocation::locationChanged,
					this,
					redisplay);

		if (const auto ihct = qobject_cast<IHaveContactTune*> (entryObj))
			connect (&ihct->GetContactTuneEmitter (),
					&Emitters::ContactTune::tuneChanged,
					this,
					redisplay);

		if (const auto ihcm = qobject_cast<IHaveContactMood*> (entryObj))
			connect (&ihcm->GetContactMoodEmitter (),
					&Emitters::ContactMood::moodChanged,
					this,
					redisplay);

		if (const auto ihca = qobject_cast<IHaveContactActivity*> (entryObj))
			connect (&ihca->GetContactActivityEmitter (),
					&Emitters::ContactActivity::activityChanged,
					this,
					redisplay);
	}

	namespace
	{
		void FormatMood (QString& tip, const std::optional<MoodInfo>& moodInfo)
		{
			if (!moodInfo)
				return;

			tip += "<div>" + Core::tr ("Mood:") + ' ';
			tip += Util::SingleLine (MoodDialog::ToHumanReadable (moodInfo->Mood_)).ToHtml ();
			if (!moodInfo->Text_.IsEmpty ())
				tip += " (" + Util::SingleLine (moodInfo->Text_).ToHtml () + ")";
			tip += "</div>";
		}

		void FormatActivity (QString& tip, const std::optional<ActivityInfo>& actInfo)
		{
			if (!actInfo)
				return;

			tip += "<div>" + Core::tr ("Activity:") + ' ';
			tip += Util::SingleLine (ActivityDialog::ToHumanReadable (actInfo->General_)).ToHtml ();
			const auto& specific = ActivityDialog::ToHumanReadable (actInfo->Specific_);
			if (!specific.IsEmpty ())
				tip += " (" + Util::SingleLine (specific).ToHtml () + ")";
			if (!actInfo->Text_.IsEmpty ())
				tip += " (" + Util::SingleLine (actInfo->Text_).ToHtml () + ")";
			tip += "</div>";
		}

		QString FormatWith (const QString& field, std::integral auto additional, auto formatter)
		{
			const auto base = Util::SingleLine (Util::PlainTextString { field }).ToHtml ();
			if (base.isEmpty ())
				return {};

			return additional ?
					base + " ("_qs + formatter (additional) + ')' :
					base;
		}

		void FormatTune (QString& tip, const std::optional<Media::AudioInfo>& tuneInfo)
		{
			if (!tuneInfo)
				return;

			auto row = [] (const QString& iconName, const QString& line)
			{
				if (line.isEmpty ())
					return line;
				return R"(
					<tr>
						<td valign='middle'><img src='theme:///%1' width='%2' height='%2' /></td>
						<td valign='middle'>&nbsp;%3</td>
					</tr>
				)"_qs.arg (iconName, PxSizeStr, line);
			};

			QStringList parts
			{
				row ("audio-input-microphone"_qs, Util::SingleLine (Util::PlainTextString { tuneInfo->Artist_ }).ToHtml ()),
				row ("media-optical"_qs, FormatWith (tuneInfo->Album_, tuneInfo->Year_, [] (auto val) { return QString::number (val); })),
				row ("audio-x-generic"_qs, FormatWith (tuneInfo->Title_, tuneInfo->Length_, &Util::MakeTimeFromLong)),
			};
			parts.removeAll ({});

			if (!parts.isEmpty ())
				tip += "<div>"_qs + Core::tr ("Now listening to:") +
						"<table cellspacing='0' cellpadding='0' style='margin-left: %1px;'>"_qs.arg (PxSizeStr) +
						parts.join (QString {}) +
						"</table></div>"_qs;
		}

		Util::PlainTextString DescribeLocation (const LocationInfo& location)
		{
			Util::PlainTextString place;
			for (const auto field : { &LocationInfo::Locality_, &LocationInfo::Region_, &LocationInfo::Country_ })
				if (const auto& part = location.*field;
					!part.IsEmpty ())
					place = place.IsEmpty () ? part : place + ", "_pts + part;
			if (!place.IsEmpty ())
				return place;

			for (const auto field : { &LocationInfo::Description_, &LocationInfo::Text_ })
				if (const auto& text = location.*field;
					!text.IsEmpty ())
					return text;

			if (location.Latitude_ && location.Longitude_)
				return Util::PlainTextString { QString::number (*location.Latitude_, 'f', 5) + ", " + QString::number (*location.Longitude_, 'f', 5) };

			return {};
		}

		void FormatLocation (QString& tip, const std::optional<LocationInfo>& location)
		{
			if (!location)
				return;

			if (const auto& description = DescribeLocation (*location);
				!description.IsEmpty ())
				tip += "<div>" + CLTooltipManager::tr ("Location:") + ' ' + Util::SingleLine (description).ToHtml () + "</div>";
		}

		void FormatMucPerms (QString& tip, IMUCPerms *mucPerms, ICLEntry& entry)
		{
			if (!mucPerms)
				return;

			tip += "<hr />";
			const auto& perms = mucPerms->GetPerms (entry);
			for (const auto& pair : perms.asKeyValueRange ())
			{
				const auto& permClass = pair.first;

				tip += mucPerms->GetUserString (permClass).UnsafeUnwrap ();
				tip += ": ";

				const auto& users = Util::Map (pair.second,
						[mucPerms] (const QByteArray& perm) { return mucPerms->GetUserString (perm).UnsafeUnwrap (); });
				tip += users.join ("; ");
				tip += "<br />";
			}
		}
	}

	namespace
	{
		void FormatClientInfo (QString& tip,
				const QMap<QString, QVariant>& info,
				const QIcon& icon)
		{
			QString clientIconString;
			if (!icon.isNull ())
			{
				const auto& data = Util::GetAsBase64Src (icon.pixmap (16, 16).toImage ());
				clientIconString = "&nbsp;&nbsp;&nbsp;<img src='" + data + "'/>";
			}

			bool clientIconInserted = false;

			if (info.contains ("client_name"))
			{
				tip += "<br />" + CLTooltipManager::tr ("Using:") + ' ' + info.value ("client_name").toString ().toHtmlEscaped ();

				if (!info.contains ("client_version"))
				{
					tip += clientIconString;
					clientIconInserted = true;
				}
			}
			if (info.contains ("client_version"))
			{
				tip += " " + info.value ("client_version").toString ().toHtmlEscaped ();

				tip += clientIconString;
				clientIconInserted = true;
			}
			if (info.contains ("client_remote_name"))
			{
				tip += "<br />" + CLTooltipManager::tr ("Claiming:") + ' ' + info.value ("client_remote_name").toString ().toHtmlEscaped ();

				if (!clientIconInserted)
					tip += clientIconString;
			}
			if (info.contains ("client_os"))
				tip += "<br />" + CLTooltipManager::tr ("OS:") + ' ' + info.value ("client_os").toString ().toHtmlEscaped ();
		}
	}

	QString CLTooltipManager::GetTooltip (ICLEntry *entry)
	{
		if (const auto ihet = qobject_cast<IHaveEntityTime*> (entry->GetQObject ()))
			ihet->UpdateEntityTime ();

		QString tip = "<table border='0'><tr><td>";

		const auto& icons = ResourcesManager::Instance ().GetClientIconForEntry (entry);

		if (entry->GetEntryType () != ICLEntry::EntryType::MUC)
		{
			const auto avatarSize = XmlSettingsManager::Instance ().property ("CLAvatarsSize").toInt ();
			const auto cached = Avatars_.GetAvatarImageIfCached (entry->GetGlobalStrongestId (), IAvatarsManager::Scaled { avatarSize });
			tip += "<img src=\"" + GetAvatarUrl (*entry, cached).toString (QUrl::FullyEncoded).toHtmlEscaped () + "\" />";
			tip += "</td><td>";
		}

		tip += "<strong>" + Util::SingleLine (entry->GetEntryName ()).ToHtml () + "</strong>";
		tip += "&nbsp;(<em>" + entry->GetHumanReadableAddress ().toHtmlEscaped () + "</em>)";
		tip += Status2Str (entry->GetStatus ());
		if (entry->GetEntryType () != ICLEntry::EntryType::PrivateChat)
		{
			tip += "<br />";
			tip += tr ("In groups:") + ' ' + entry->Groups ().join ("; ").toHtmlEscaped ();
		}

		const QStringList& variants = entry->Variants ();

		if (auto mucEntry = qobject_cast<IMUCEntry*> (entry->GetParentCLEntryObject ()))
		{
			const QString& jid = mucEntry->GetRealId (*entry);
			tip += "<br />" + tr ("Real ID:") + ' ';
			tip += jid.isEmpty () ? tr ("unknown") : jid.toHtmlEscaped ();
		}

		FormatMucPerms (tip,
				qobject_cast<IMUCPerms*> (entry->GetParentCLEntryObject ()),
				*entry);

		const auto proxy = std::make_shared<Util::DefaultHookProxy> ();
		proxy->SetValue ("tooltip", tip);
		emit hookTooltipBeforeVariants (proxy, entry->GetQObject ());
		proxy->FillValue ("tooltip", tip);

		auto cleanupBR = [&tip] ()
		{
			tip = tip.trimmed ();
			while (tip.endsWith ("<br />"))
			{
				tip.chop (6);
				tip = tip.trimmed ();
			}
		};

		cleanupBR ();

		if (IsOnline (entry->GetStatus ().State_))
		{
			if (const auto iHaveActivity = qobject_cast<IHaveContactActivity*> (entry->GetQObject ()))
				FormatActivity (tip, iHaveActivity->GetUserActivity ());
			if (const auto iHaveMood = qobject_cast<IHaveContactMood*> (entry->GetQObject ()))
				FormatMood (tip, iHaveMood->GetUserMood ());
			if (const auto iHaveTune = qobject_cast<IHaveContactTune*> (entry->GetQObject ()))
				FormatTune (tip, iHaveTune->GetUserTune ());
			if (const auto iHaveLocation = qobject_cast<IHaveContactLocation*> (entry->GetQObject ()))
				FormatLocation (tip, iHaveLocation->GetUserLocation ());
		}

		for (const auto& variant : variants)
		{
			const auto& info = entry->GetClientInfo (variant);

			tip += "<hr />";
			if (!variant.isEmpty ())
			{
				tip += "<strong>" + Util::SingleLine (Util::PlainTextString { variant }).ToHtml ();
				if (info.contains ("priority"))
					tip += " (" + QString::number (info.value ("priority").toInt ()) + ")";
				tip += "</strong>";
			}
			if (!variant.isEmpty () || variants.size () > 1)
				tip += Status2Str (entry->GetStatus (variant));

			FormatClientInfo (tip, info, icons.value (variant));

			if (info.contains ("client_time"))
			{
				const auto& datetime = info.value ("client_time").toDateTime ();
				const auto& dateStr = Util::GetLocale ().toString (datetime);
				tip += "<br />" + tr ("Client time:") + ' ' + dateStr;
			}

			if (info.contains ("custom_user_visible_map"))
			{
				const auto& map = info ["custom_user_visible_map"].toMap ();
				for (const auto& pair : map.asKeyValueRange ())
					tip += "<br />" + pair.first + ": " + pair.second.toString ().toHtmlEscaped () + "<br />";
			}
		}

		cleanupBR ();

		tip += "</td></tr></table>";

		return tip;
	}

	void CLTooltipManager::RedisplayTooltip (ICLEntry *entry)
	{
		emit redisplayTooltip (entry->GetGlobalStrongestId ());
	}
}
}
