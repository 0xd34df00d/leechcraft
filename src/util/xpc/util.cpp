/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "util.h"
#include <QStandardItem>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <util/sll/qtutil.h>
#include <interfaces/idatafilter.h>
#include <interfaces/core/ientitymanager.h>
#include <interfaces/core/ipluginsmanager.h>
#include <util/xpc/an/entityfields.h>
#include <util/xpc/entityconstants.h>
#include <interfaces/ipersistentstorageplugin.h>
#include <interfaces/ijobholder.h>

Q_DECLARE_METATYPE (QVariantList*);

namespace LC::Util
{
	namespace
	{
		RichTextString GuessFormat (const QString& text)
		{
			return Qt::mightBeRichText (text) ?
					RichTextString { text } :
					PlainTextString { text };
		}
	}

	Entity MakeAN (const QString& header, const QString& text, Priority priority,
			const QByteArray& senderID, const QString& cat, const QString& type,
			const QString& id, const QStringList& visualPath,
			int delta, int count)
	{
		return MakeAN (header, GuessFormat (text), priority, senderID, cat, type, id, visualPath, delta, count);
	}

	Entity MakeAN (const QString& header, const RichTextString& text, Priority priority,
			const QByteArray& senderID, const QString& cat, const QString& type,
			const QString& id, const QStringList& visualPath,
			int delta, int count)
	{
		auto e = MakeNotification (header, text, priority);
		e.Additional_ [AN::EF::SenderID] = senderID;
		e.Additional_ [AN::EF::EventCategory] = cat;
		e.Additional_ [AN::EF::EventID] = id;
		e.Additional_ [AN::EF::VisualPath] = visualPath;
		e.Additional_ [AN::EF::EventType] = type;
		if (delta)
			e.Additional_ [AN::EF::DeltaCount] = delta;
		else
			e.Additional_ [AN::EF::Count] = count;
		return e;
	}

	Entity MakeANRule (const PlainTextString& title, const QByteArray& senderID,
			const QString& cat, const QStringList& types, AN::NotifyFlags flags,
			bool openConfiguration, const QList<std::pair<QString, AN::ValueMatcher>>& fields)
	{
		auto e = MakeNotification (title, RichTextString {}, {});
		e.Additional_ [AN::EF::SenderID] = senderID;
		e.Additional_ [AN::EF::EventID] = QStringLiteral ("org.LC.AdvNotifications.RuleRegister");
		e.Additional_ [AN::EF::EventCategory] = cat;
		e.Additional_ [AN::EF::EventType] = types;
		e.Additional_ [AN::EF::OpenConfiguration] = openConfiguration;
		e.Mime_ += "-rule-create";

		for (const auto& field : fields)
			e.Additional_ [field.first] = QVariant::fromValue (field.second);

		if (flags & AN::NotifySingleShot)
			e.Additional_ [AN::EF::IsSingleShot] = true;
		if (flags & AN::NotifyTransient)
			e.Additional_ [AN::EF::NotifyTransient] = true;
		if (flags & AN::NotifyPersistent)
			e.Additional_ [AN::EF::NotifyPersistent] = true;
		if (flags & AN::NotifyAudio)
			e.Additional_ [AN::EF::NotifyAudio] = true;

		return e;
	}

	QList<QObject*> GetDataFilters (const QVariant& data, IEntityManager* manager)
	{
		const auto& e = MakeEntity (data, QString (), {}, QStringLiteral ("x-leechcraft/data-filter-request"));
		const auto& handlers = manager->GetPossibleHandlers (e);

		QList<QObject*> result;
		std::copy_if (handlers.begin (), handlers.end (), std::back_inserter (result),
				[] (QObject *obj) { return qobject_cast<IDataFilter*> (obj); });
		return result;
	}

	Entity MakeEntity (const QVariant& entity,
			const QString& location,
			TaskParameters tp,
			const QString& mime)
	{
		Entity result;
		result.Entity_ = entity;
		result.Location_ = location;
		result.Parameters_ = tp;
		result.Mime_ = mime;
		return result;
	}

	Entity MakeNotification (const QString& header, const QString& text, Priority priority)
	{
		return MakeNotification (header, GuessFormat (text), priority);
	}

	Entity MakeNotification (const QString& header, const RichTextString& text, Priority priority)
	{
		auto result = MakeEntity (header,
				{},
				AutoAccept | OnlyHandle,
				QStringLiteral ("x-leechcraft/notification"));
		result.Additional_ [QStringLiteral ("Text")] = text.ToHtml ();
		result.Additional_ [QStringLiteral ("Priority")] = QVariant::fromValue (priority);
		return result;
	}

	Entity MakeNotification (const PlainTextString& header, const RichTextString& text, Priority priority)
	{
		return MakeNotification (header.GetPlainText (), text, priority);
	}

	Entity MakeNotificationClose (const QString& notificationId)
	{
		return MakeEntity (notificationId, {}, AutoAccept | OnlyHandle, Mimes::NotificationClose);
	}

	RichTextString GetNotificationText (const Entity& notification)
	{
		return RichTextString { notification.Additional_ [EF::Text].toString () };
	}

	QString ToPlainText (const RichTextString& text)
	{
		QTextDocument doc;
		doc.setHtml (text.ToHtml ());

		QStringList lines;
		for (auto block = doc.begin (); block.isValid (); block = block.next ())
			lines << GetListItemPrefix (block) + block.text ();

		auto plain = lines.join (u'\n');
		plain.replace (QChar::LineSeparator, u'\n');
		plain.replace (QChar::Nbsp, u' ');
		plain.remove (QChar::ObjectReplacementCharacter);
		return plain;
	}

	QString GetListItemPrefix (const QTextBlock& block)
	{
		const auto list = block.textList ();
		if (!list)
			return {};

		const auto& format = list->format ();
		switch (format.style ())
		{
		case QTextListFormat::ListDisc:
		case QTextListFormat::ListCircle:
		case QTextListFormat::ListSquare:
			return u"• "_qs;
		case QTextListFormat::ListDecimal:
		case QTextListFormat::ListLowerAlpha:
		case QTextListFormat::ListUpperAlpha:
		case QTextListFormat::ListLowerRoman:
		case QTextListFormat::ListUpperRoman:
			return QString::number (format.start () + list->itemNumber (block)) + ". "_qs;
		default:
			return {};
		}
	}

	Entity MakeANCancel (const Entity& event)
	{
		Entity e = MakeNotification (event.Entity_.toString (), RichTextString {}, Priority::Info);
		e.Additional_ [AN::EF::SenderID] = event.Additional_ [AN::EF::SenderID];
		e.Additional_ [AN::EF::EventID] = event.Additional_ [AN::EF::EventID];
		e.Additional_ [AN::EF::EventCategory] = AN::CatEventCancel;
		return e;
	}

	Entity MakeANCancel (const QByteArray& senderId, const QString& eventId)
	{
		Entity e = MakeNotification (QString (), RichTextString {}, Priority::Info);
		e.Additional_ [AN::EF::SenderID] = senderId;
		e.Additional_ [AN::EF::EventID] = eventId;
		e.Additional_ [AN::EF::EventCategory] = AN::CatEventCancel;
		return e;
	}

	QVariant GetPersistentData (const QByteArray& key,
			const ICoreProxy_ptr& proxy)
	{
		const auto& plugins = proxy->GetPluginsManager ()->
				GetAllCastableTo<IPersistentStoragePlugin*> ();
		for (const auto plug : plugins)
		{
			const auto& storage = plug->RequestStorage ();
			if (!storage)
				continue;

			const auto& value = storage->Get (key);
			if (!value.isNull ())
				return value;
		}
		return {};
	}
}
