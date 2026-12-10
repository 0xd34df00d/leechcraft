/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "findproxy.h"
#include <algorithm>
#include <ranges>
#include <interfaces/structures.h>

namespace LC
{
namespace HistoryHolder
{
	namespace
	{
		std::optional<QRegularExpression> MakeRegex (const Request& r)
		{
			switch (r.Type_)
			{
			case Request::RTWildcard:
				return QRegularExpression::fromWildcard (r.String_,
						r.CaseSensitive_ ? Qt::CaseSensitive : Qt::CaseInsensitive,
						QRegularExpression::UnanchoredWildcardConversion);
			case Request::RTRegexp:
				return QRegularExpression
				{
					r.String_,
					r.CaseSensitive_ ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption
				};
			default:
				return {};
			}
		}
	}

	FindProxy::FindProxy (const QAbstractItemModel_ptr& model, const Request& r, const ITagsManager& tm)
	: Src_ { model }
	, R_ (r)
	, Regex_ { MakeRegex (r) }
	{
		setSourceModel (model.get ());
		SetTagsRole (+CustomDataRoles::Tags, tm);

		if (!Regex_)
		{
			SetFilterString (r.String_);
			SetCaseSensitivity (r.CaseSensitive_ ? Qt::CaseSensitive : Qt::CaseInsensitive);
			SetTagsMode (r.Type_ == Request::RTTag);
		}
	}

	QAbstractItemModel* FindProxy::GetModel ()
	{
		return this;
	}

	QByteArray FindProxy::GetUniqueSearchID () const
	{
		return QString { "org.LeechCraft.HistoryHolder.%1.%2" }
				.arg (R_.Type_)
				.arg (R_.String_)
				.toUtf8 ();
	}

	QStringList FindProxy::GetCategories () const
	{
		return { R_.Category_ };
	}

	bool FindProxy::filterAcceptsRow (int row, const QModelIndex& parent) const
	{
		if (!Regex_)
			return TagsFilterModel::filterAcceptsRow (row, parent);

		if (!Regex_->isValid ())
			return false;

		const auto model = sourceModel ();
		return std::ranges::any_of (std::views::iota (0, model->columnCount (parent)),
				[&] (int column)
				{
					const auto& text = model->index (row, column, parent).data ().toString ();
					return Regex_->match (text).hasMatch ();
				});
	}
}
}
