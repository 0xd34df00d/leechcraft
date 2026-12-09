/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "unhandlednotificationskeeper.h"
#include <optional>
#include <QStandardItemModel>
#include <QUrl>
#include <interfaces/structures.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ipluginsmanager.h>
#include <util/xpc/an/entityfields.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/util.h>
#include <interfaces/an/ianemitter.h>
#include <util/xpc/anutil.h>
#include <util/xpc/stdanfields.h>
#include <util/sll/prelude.h>
#include <util/sll/qtutil.h>

namespace LC::AdvancedNotifications
{
	namespace
	{
		EventKey GetEventKey (const Entity& e)
		{
			return
			{
				e.Additional_ [AN::EF::SenderID].toByteArray (),
				e.Additional_ [AN::EF::EventID].toString ()
			};
		}

		const int FieldMatcherRole = Qt::UserRole + 2;

		std::optional<AN::ValueMatcher> ExactMatcher (const QVariant& value, QMetaType::Type type)
		{
			using SVM = AN::StringValueMatcher;

			switch (type)
			{
			case QMetaType::Bool:
				return AN::BoolValueMatcher { value.toBool () };
			case QMetaType::Int:
				return AN::IntValueMatcher { .Boundary_ = value.toInt (), .Ops_ = AN::IntValueMatcher::OEqual };
			case QMetaType::QString:
				return SVM { .Pattern_ = SVM::Exact { value.toString () } };
			case QMetaType::QUrl:
				return SVM { .Pattern_ = SVM::Exact { value.toUrl ().toString () } };
			default:
				return {};
			}
		}
	}

	UnhandledNotificationsKeeper::UnhandledNotificationsKeeper (QObject *parent)
	: QObject { parent }
	, Model_ { new QStandardItemModel { this } }
	{
		//: Column header of the missed notifications list.
		Model_->setHorizontalHeaderLabels ({ tr ("Title"), tr ("Text"), tr ("Category"), tr ("Type") });
	}

	void UnhandledNotificationsKeeper::AddUnhandled (const Entity& e)
	{
		const auto& key = GetEventKey (e);
		if (const auto previous = EventRows_.take (key))
			Model_->removeRow (previous->row ());

		const int maxCount = 1000;
		while (Model_->rowCount () >= maxCount)
		{
			const auto oldestRow = Model_->rowCount () - 1;
			EventRows_.remove (GetEventKey (Model_->item (oldestRow)->data ().value<Entity> ()));
			Model_->removeRow (oldestRow);
		}

		const auto& category = e.Additional_ [AN::EF::EventCategory].toString ();
		const auto& type = e.Additional_ [AN::EF::EventType].toString ();

		QList<QStandardItem*> row
		{
			new QStandardItem { e.Entity_.toString () },
			new QStandardItem { Util::ToPlainText (Util::GetNotificationText (e)).simplified () },
			new QStandardItem { Util::AN::GetCategoryName (category) },
			new QStandardItem { Util::AN::GetTypeName (type) }
		};
		for (const auto item : row)
			item->setEditable (false);

		auto stored = e;
		stored.Additional_.remove (EF::NotificationCloseWatch);
		row [0]->setData (QVariant::fromValue (stored));

		auto possibleFields = Util::GetStdANFields (category) + Util::GetStdANFields (type);
		const auto& sender = e.Additional_ [AN::EF::SenderID].toByteArray ();
		if (const auto iane = qobject_cast<IANEmitter*> (GetProxyHolder ()->GetPluginsManager ()->GetPluginByID (sender)))
			possibleFields += iane->GetANFields ();

		for (const auto& fieldData : possibleFields)
			if (e.Additional_.contains (fieldData.ID_))
			{
				const auto& value = e.Additional_ [fieldData.ID_];
				QList<QStandardItem*> subrow
				{
					new QStandardItem { fieldData.Name_ },
					new QStandardItem { Util::AN::GetFieldValueName (fieldData, value.toString ()) },
					new QStandardItem { fieldData.Description_ }
				};

				const auto matcher = ExactMatcher (value, fieldData.Type_);
				for (const auto item : subrow)
				{
					item->setEditable (false);
					item->setEnabled (matcher.has_value ());
				}

				subrow [0]->setData (fieldData.ID_);
				if (matcher)
					subrow [0]->setData (QVariant::fromValue (*matcher), FieldMatcherRole);

				row [0]->appendRow (subrow);
			}

		Model_->insertRow (0, row);
		EventRows_ [key] = row [0];
	}

	QAbstractItemModel* UnhandledNotificationsKeeper::GetUnhandledModel () const
	{
		return Model_;
	}

	namespace
	{
		auto BuildHierarchy (const QList<QStandardItem*>& allItems)
		{
			QHash<QStandardItem*, QList<QStandardItem*>> result;
			for (const auto& item : allItems)
				if (const auto& parent = item->parent ())
					result [parent] << item;
				else
					result.try_emplace (item);
			return result;
		}
	}

	QList<Entity> UnhandledNotificationsKeeper::GetRulesEntities (const QList<QModelIndex>& idxs) const
	{
		QList<Entity> result;

		const auto& allItems = Util::Map (idxs,
				[this] (const QModelIndex& idx) { return Model_->itemFromIndex (idx); });
		const auto& hierarchy = BuildHierarchy (allItems);

		for (const auto& pair : hierarchy.asKeyValueRange ())
		{
			const auto& entityNode = pair.first;
			const auto& fieldNodes = pair.second;
			auto entity = entityNode->data ().value<Entity> ();
			for (int i = 0; i < entityNode->rowCount (); ++i)
			{
				const auto& fieldNode = entityNode->child (i);
				const auto& fieldId = fieldNode->data ().toString ();
				const auto& matcher = fieldNode->data (FieldMatcherRole);
				if (fieldNodes.contains (fieldNode) && matcher.isValid ())
					entity.Additional_ [fieldId] = matcher;
				else
					entity.Additional_.remove (fieldId);
			}

			entity.Entity_ = Util::AN::GetTypeName (entity.Additional_ [AN::EF::EventType].toString ());
			result << entity;
		}

		return result;
	}
}
