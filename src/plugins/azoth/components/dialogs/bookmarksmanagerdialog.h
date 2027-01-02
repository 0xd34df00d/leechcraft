/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QDialog>
#include <QMap>
#include <util/sll/trackingpointer.h>
#include <util/threads/coro/corocontext.h>
#include <util/threads/coro/taskfwd.h>
#include "ui_bookmarksmanagerdialog.h"

class QStandardItemModel;
class QStandardItem;

namespace LC
{
namespace Azoth
{
	class AccountsManager;
	class IMUCJoinWidget;
	class IMUCBookmarkEditorWidget;
	class IAccount;

	class BookmarksManagerDialog : public QDialog
	{
		Q_OBJECT

		Ui::BookmarksManagerDialog Ui_;
		QStandardItemModel *BMModel_;

		Util::TrackingPointer<IAccount> CurrentAccount_;
	public:
		explicit BookmarksManagerDialog (const AccountsManager&, QWidget* = nullptr);

		bool FocusOn (IAccount*);
		void SuggestSaving (QObject*);
	private:
		void AddAccount (IAccount&);
		void RemoveAccount (IAccount&);

		void Save ();
		QStandardItem* GetSelectedItem () const;
		QStandardItem* FindItem (const QVariantMap&) const;
		void ReloadModel ();

		Util::ContextTask<void> AddBookmark (QVariantMap);
		Util::ContextTask<void> ModifyBookmark ();
		Util::ContextTask<void> RemoveBookmark ();
	private slots:
		void on_AccountBox__currentIndexChanged (int);
		void handleBookmarksChanged ();
		void on_MoveUp__released ();
		void on_MoveDown__released ();

	LC_CORO_CONTEXT
	};
}
}
