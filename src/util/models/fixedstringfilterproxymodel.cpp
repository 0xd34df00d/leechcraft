/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "fixedstringfilterproxymodel.h"
#include <algorithm>
#include <QtDebug>
#include "modeliterator.h"

namespace LC::Util
{
	namespace
	{
		void ReportIgnoredQtFilter (const QObject *model, const char *qtFilter, const char *replacement)
		{
			qCritical ().nospace () << model << ": FixedStringFilterProxyModel ignores QSortFilterProxyModel's "
					<< qtFilter << ", use " << replacement << " instead";
		}
	}

	FixedStringFilterProxyModel::FixedStringFilterProxyModel (QObject *parent)
	: FixedStringFilterProxyModel { Qt::CaseInsensitive, parent }
	{
	}

	FixedStringFilterProxyModel::FixedStringFilterProxyModel (Qt::CaseSensitivity cs, QObject *parent)
	: QSortFilterProxyModel { parent }
	{
		Filter_.setCaseSensitivity (cs);
		setRecursiveFilteringEnabled (true);

		FilterRegexGuard_ = bindableFilterRegularExpression ().addNotifier ([this]
				{
					ReportIgnoredQtFilter (this,
							"filter regular expression and case sensitivity",
							"SetFilterString () and SetCaseSensitivity ()");
				});
		FilterKeyColumnGuard_ = bindableFilterKeyColumn ().addNotifier ([this]
				{ ReportIgnoredQtFilter (this, "filter key column", "SetFilterColumns ()"); });
		connect (this,
				&QSortFilterProxyModel::filterRoleChanged,
				this,
				[this] { ReportIgnoredQtFilter (this, "filter role", "SetFilterRoles ()"); });
	}

	void FixedStringFilterProxyModel::SetCaseSensitivity (Qt::CaseSensitivity cs)
	{
		if (cs == Filter_.caseSensitivity ())
			return;

		beginFilterChange ();
		Filter_.setCaseSensitivity (cs);
		endFilterChange (Direction::Rows);
	}

	Qt::CaseSensitivity FixedStringFilterProxyModel::GetCaseSensitivity () const
	{
		return Filter_.caseSensitivity ();
	}

	void FixedStringFilterProxyModel::SetFilterRoles (const QList<int>& roles)
	{
		if (roles == Roles_)
			return;

		beginFilterChange ();
		Roles_ = roles;
		endFilterChange (Direction::Rows);
	}

	QList<int> FixedStringFilterProxyModel::GetFilterRoles () const
	{
		return Roles_;
	}

	void FixedStringFilterProxyModel::SetFilterColumns (const QList<int>& columns)
	{
		if (columns == Columns_)
			return;

		beginFilterChange ();
		Columns_ = columns;
		endFilterChange (Direction::Rows);
	}

	QList<int> FixedStringFilterProxyModel::GetFilterColumns () const
	{
		return Columns_;
	}

	void FixedStringFilterProxyModel::SetFilterString (const QString& filter)
	{
		if (Filter_.pattern () == filter)
			return;

		beginFilterChange ();
		Filter_.setPattern (filter);
		UpdateDerivedFilter (filter);
		endFilterChange (Direction::Rows);
	}

	QString FixedStringFilterProxyModel::GetFilterString () const
	{
		return Filter_.pattern ();
	}

	bool FixedStringFilterProxyModel::IsFilterSet () const
	{
		return !Filter_.patternView ().isEmpty ();
	}

	bool FixedStringFilterProxyModel::IsMatch (const QString& text) const
	{
		return Filter_.indexIn (text) >= 0;
	}

	void FixedStringFilterProxyModel::UpdateDerivedFilter (const QString&)
	{
	}

	bool FixedStringFilterProxyModel::filterAcceptsRow (int row, const QModelIndex& parent) const
	{
		if (!IsFilterSet ())
			return true;

		const auto matches = [this] (const QModelIndex& idx)
		{
			return std::ranges::any_of (Roles_,
					[this, &idx] (int role) { return IsMatch (idx.data (role).toString ()); });
		};

		return Columns_.isEmpty () ?
				std::ranges::any_of (AllModelColumns (*sourceModel (), row, parent), matches) :
				std::ranges::any_of (Columns_,
						[&] (int col) { return matches (sourceModel ()->index (row, col, parent)); });
	}
}
