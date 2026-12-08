/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "proxyobject.h"
#include <algorithm>
#include <concepts>
#include <variant>
#include <QInputDialog>
#include <QtDebug>
#include <util/xpc/util.h>
#include <util/xpc/passutils.h>
#include <util/sys/sysinfo.h>
#include <util/sll/qobjectrefcast.h>
#include <util/sll/qtutil.h>
#include <util/sll/prelude.h>
#include <util/sll/visitor.h>
#include <util/sll/unreachable.h>
#include "util/azoth/util.h"
#include "interfaces/azoth/iaccount.h"
#include "components/util/gui.h"
#include "core.h"
#include "xmlsettingsmanager.h"
#include "chattabsmanager.h"
#include "coremessage.h"
#include "unreadqueuemanager.h"
#include "resourcesmanager.h"
#include "customstatusesmanager.h"
#include "hooksinstance.h"

namespace LC::Azoth
{
	FormatterProxyObject::FormatterProxyObject ()
	: LinkRegexp_ { R"(((?:(?:\w+://)|(?:xmpp:|mailto:|www\.|magnet:|irc:))[^\s<]+))", QRegularExpression::CaseInsensitiveOption }
	{
	}

	QList<QColor> FormatterProxyObject::GenerateColors (const QString& scheme, QColor bg) const
	{
		return Azoth::GenerateColors (scheme, bg);
	}

	QString FormatterProxyObject::GetNickColor (const QString& nick, const QList<QColor>& colors) const
	{
		return Azoth::GetNickColor (nick, colors);
	}

	QString FormatterProxyObject::FormatNickname (QString nick, QObject *obj, const QString& color) const
	{
		return Core::Instance ().FormatNickname (std::move (nick), qobject_cast<IMessage*> (obj), color);
	}

	QString FormatterProxyObject::EscapeBody (QString body, IMessage::EscapePolicy escape) const
	{
		switch (escape)
		{
		case IMessage::EscapePolicy::NoEscape:
			return body;
		case IMessage::EscapePolicy::Escape:
			return body
					.replace ('&', "&amp;"_ql)
					.replace ('"', "&quot;"_ql)
					.replace ('<', "&lt;"_ql)
					.replace ('>', "&gt;"_ql)
					.replace ('\\', R"(\\)"_ql)
					;
		}

		qWarning () << "EscapeBody(): unknown escape policy:"
				<< static_cast<int> (escape);
		return body;
	}

	QString FormatterProxyObject::FormatBody (QString body, QObject *obj, const QList<QColor>& coloring) const
	{
		return Core::Instance ().FormatBody (std::move (body), qobject_cast<IMessage*> (obj), coloring);
	}

	const auto MaxBodySize4Links = 10 * 1024;

	namespace
	{
		bool IsLinkEscaped (const QString& body, int pos)
		{
			return pos > 0 && std::ranges::contains (R"("=\)", body.at (pos - 1));
		}

		struct StopReplace {};

		struct ReplaceAdvance
		{
			qsizetype Shift_;

			explicit ReplaceAdvance (qsizetype shift)
			: Shift_ { std::max<qsizetype> (shift, 1) }
			{
			}
		};

		using ReplacerResult = std::variant<StopReplace, ReplaceAdvance>;

		template<typename R>
		void ReplaceByRegexp (QString& body,
				const QRegularExpression& rx,
				R&& replacer)
			requires requires { { replacer (body, QRegularExpressionMatch {}) } -> std::convertible_to<ReplacerResult>; }
		{
			int pos = 0;
			bool keepGoing = true;
			while (keepGoing)
			{
				const auto& match = rx.match (body, pos);
				if (!match.hasMatch ())
					return;

				Util::Visit (ReplacerResult { replacer (body, match) },
						[&] (StopReplace) { keepGoing = false; },
						[&] (ReplaceAdvance adv) { pos = match.capturedStart (0) + adv.Shift_; });
			}
		}
	}

	void FormatterProxyObject::FormatLinks (QString& body)
	{
		if (body.size () > MaxBodySize4Links)
			return;

		ReplaceByRegexp (body, LinkRegexp_,
				[] (QString& body, const QRegularExpressionMatch& match)
				{
					const auto& link = match.captured (1);

					const auto pos = match.capturedStart (1);
					if (IsLinkEscaped (body, pos))
						return ReplaceAdvance { link.size () };

					auto trimmed = link.trimmed ();
					if (trimmed.startsWith ("www."_ql))
						trimmed.prepend ("http://");

					const auto length = XmlSettingsManager::Instance ().property ("ShortenURLLength").toInt ();
					const auto& shortened = trimmed.size () > length ?
							trimmed.left (length / 2) + "..." + trimmed.right (length / 2) :
							trimmed;

					const auto& str = "<a href=\"" + trimmed + "\" title=\"" + trimmed + "\">" + shortened + "</a>";
					body.replace (pos, link.length (), str);
					return ReplaceAdvance { str.size () };
				});
	}

	QStringList FormatterProxyObject::FindLinks (const QString& body)
	{
		if (body.size () > MaxBodySize4Links)
			return {};

		QStringList result;
		for (const auto& match : LinkRegexp_.globalMatch (body))
		{
			const auto pos = match.capturedStart (1);
			if (IsLinkEscaped (body, pos))
				continue;

			result << match.captured (1);
		}
		return result;
	}

	ProxyObject::ProxyObject (IAvatarsManager *am, EntriesManager& entries, QObject* parent)
	: QObject { parent }
	, SerializedStr2AuthStatus_
		{
			{ "None", ASNone },
			{ "To", ASTo },
			{ "From", ASFrom },
			{ "Both", ASBoth },
		}
	, AvatarsManager_ { am }
	, Entries_ { entries }
	{
	}

	QObject* ProxyObject::GetSettingsManager ()
	{
		return &XmlSettingsManager::Instance ();
	}

	void ProxyObject::SetPassword (const QString& password, QObject *accObj)
	{
		const auto acc = qobject_cast<IAccount*> (accObj);
		const auto& key = "org.LeechCraft.Azoth.PassForAccount/" + acc->GetAccountId ().ToUtf8 ();
		Util::SavePassword (password, key, Core::Instance ().GetProxy ());
	}

	QString ProxyObject::GetAccountPassword (QObject *accObj, bool useStored)
	{
		const auto acc = qobject_cast<IAccount*> (accObj);
		const auto& key = "org.LeechCraft.Azoth.PassForAccount/" + acc->GetAccountId ().ToUtf8 ();
		return Util::GetPassword (key,
				tr ("Enter password for %1:")
						.arg (acc->GetAccountName ()),
				Core::Instance ().GetProxy (),
				useStored);
	}

	bool ProxyObject::IsAutojoinAllowed ()
	{
		return XmlSettingsManager::Instance ()
				.property ("IsAutojoinAllowed").toBool ();
	}

	QByteArray ProxyObject::AuthStatusToString (AuthStatus status) const
	{
		switch (status)
		{
		case ASNone:
			return "None";
		case ASTo:
			return "To";
		case ASFrom:
			return "From";
		case ASBoth:
			return "Both";
		case ASContactRequested:
			return "Requested";
		default:
			qWarning () << Q_FUNC_INFO
					<< "unknown status"
					<< status;
			return "Unknown";
		}
	}

	AuthStatus ProxyObject::AuthStatusFromString (const QByteArray& str) const
	{
		return SerializedStr2AuthStatus_.value (str, ASNone);
	}

	QObject* ProxyObject::GetAccount (const QString& accId) const
	{
		for (const auto acc : Core::Instance ().GetAccounts ())
			if (acc->GetAccountId ().ToString () == accId)
				return acc->GetQObject ();

		return nullptr;
	}

	QList<QObject*> ProxyObject::GetAllAccounts () const
	{
		return Util::Map (Core::Instance ().GetAccounts (), &IAccount::GetQObject);
	}

	ICLEntry* ProxyObject::GetEntry (const GlobalStrongestId& entryId) const
	{
		return Entries_.GetEntryOrNull (entryId);
	}

	void ProxyObject::OpenChat (const GlobalStrongestId& entryId, const QString& message, const QString& variant) const
	{
		const auto entry = Entries_.GetEntryOrNull (entryId);
		if (!entry)
		{
			qWarning () << "unknown entry ID" << entryId;
			return;
		}

		const auto mgr = Core::Instance ().GetChatTabsManager ();
		const auto chat = mgr->OpenChat (*entry, true);

		chat->insertMessageText (message);
		chat->selectVariant (variant);
	}

	QWidget* ProxyObject::FindOpenedChat (const GlobalStrongestId& entryId) const
	{
		const auto mgr = Core::Instance ().GetChatTabsManager ();
		return mgr->GetChatTab (entryId);
	}

	Util::ResourceLoader* ProxyObject::GetResourceLoader (IProxyObject::PublicResourceLoader loader) const
	{
		switch (loader)
		{
		case PRLClientIcons:
			return ResourcesManager::Instance ().GetResourceLoader (ResourcesManager::RLTClientIconLoader);
		case PRLStatusIcons:
			return ResourcesManager::Instance ().GetResourceLoader (ResourcesManager::RLTStatusIconLoader);
		case PRLSystemIcons:
			return ResourcesManager::Instance ().GetResourceLoader (ResourcesManager::RLTSystemIconLoader);
		}

		qWarning () << Q_FUNC_INFO
				<< "unknown type"
				<< loader;

		Util::Unreachable ();
	}

	QIcon ProxyObject::GetIconForState (State state) const
	{
		return ResourcesManager::Instance ().GetIconForState (state);
	}

	void ProxyObject::InjectMessage (ICLEntry& entry, const InjectedMessage& message)
	{
		using enum IMessage::Type;
		const auto [type, dir] = Util::Visit (message.Kind_,
				[] (InjectedMessage::Service) { return std::tuple { ServiceMessage, IMessage::Direction::In }; },
				[] (InjectedMessage::Chat chat)
				{
					return std::tuple { ChatMessage, static_cast<IMessage::Direction> (chat.Dir_) };
				});
		const auto entryObj = entry.GetQObject ();
		const auto msgObj = new CoreMessage { message.Body_, message.TS_, type, dir, entryObj, entryObj };
		msgObj->Store ();
	}

	QString ProxyObject::ToPlainBody (QString body)
	{
		body.replace ("<li>", "\n * ");
		auto pos = 0;
		while ((pos = body.indexOf ('<', pos)) != -1)
		{
			const auto endPos = body.indexOf ('>', pos + 1);
			body.remove (pos, endPos - pos + 1);
		}

		return body;
	}

	bool ProxyObject::IsMessageRead (QObject *msgObj)
	{
		return Core::Instance ().GetUnreadQueueManager ()->IsMessageRead (msgObj);
	}

	void ProxyObject::MarkMessagesAsRead (QObject *entryObj)
	{
		Core::Instance ().GetUnreadQueueManager ()->ClearMessagesForEntry (qobject_ref_cast<ICLEntry> (entryObj));
	}

	std::optional<CustomStatus> ProxyObject::FindCustomStatus (const QString& name) const
	{
		const auto mgr = Core::Instance ().GetCustomStatusesManager ();
		const auto& statuses = mgr->GetStates ();

		const auto pos = std::find_if (statuses.begin (), statuses.end (),
				[&name] (const CustomStatus& status)
					{ return !QString::compare (status.Name_, name, Qt::CaseInsensitive); });
		if (pos == statuses.end ())
			return {};
		return *pos;
	}

	QStringList ProxyObject::GetCustomStatusNames () const
	{
		const auto mgr = Core::Instance ().GetCustomStatusesManager ();

		QStringList result;
		for (const auto& status : mgr->GetStates ())
			result << status.Name_;
		return result;
	}

	QImage ProxyObject::GetDefaultAvatar (int size) const
	{
		return ResourcesManager::Instance ().GetDefaultAvatar (size);
	}

	void ProxyObject::RedrawItem (ICLEntry *entryObj) const
	{
		Core::Instance ().UpdateItem (entryObj);
	}

	const QObject* ProxyObject::GetFirstUnreadMessage (QObject* entryObj) const
	{
		return Core::Instance ().GetUnreadQueueManager ()->GetFirstUnreadMessage (entryObj);
	}

	IFormatterProxyObject& ProxyObject::GetFormatterProxy ()
	{
		return Formatter_;
	}

	IAvatarsManager* ProxyObject::GetAvatarsManager ()
	{
		return AvatarsManager_;
	}

	IEntriesManager& ProxyObject::GetEntriesManager ()
	{
		return Entries_;
	}

	Hooks& ProxyObject::GetHooks ()
	{
		return HooksInstance::Instance ();
	}
}
