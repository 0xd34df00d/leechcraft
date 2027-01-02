/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "bookmarksmanagerdialog.h"
#include <functional>
#include <QStandardItemModel>
#include <QMessageBox>
#include <util/gui/asyncdialogs.h>
#include <util/threads/coro.h>
#include "interfaces/azoth/imucjoinwidget.h"
#include "interfaces/azoth/imucbookmarkeditorwidget.h"
#include "interfaces/azoth/iaccount.h"
#include "interfaces/azoth/isupportbookmarks.h"
#include "interfaces/azoth/imucprotocol.h"
#include "util/azoth/util.h"
#include "components/managers/accountsmanager.h"
#include "bookmarkeditdialog.h"

namespace LC
{
namespace Azoth
{
	BookmarksManagerDialog::BookmarksManagerDialog (const AccountsManager& accounts, QWidget *parent)
	: QDialog (parent)
	, BMModel_ (new QStandardItemModel (this))
	{
		setAttribute (Qt::WA_DeleteOnClose, true);

		Ui_.setupUi (this);
		Ui_.BookmarksTree_->setModel (BMModel_);

		connect (Ui_.AddButton_,
				&QPushButton::released,
				this,
				[this] { AddBookmark ({}); });
		connect (Ui_.ModifyButton_,
				&QPushButton::released,
				this,
				&BookmarksManagerDialog::ModifyBookmark);
		connect (Ui_.RemoveButton_,
				&QPushButton::released,
				this,
				&BookmarksManagerDialog::RemoveBookmark);

		accounts.OnEachAccount (*this, std::bind_front (&BookmarksManagerDialog::AddAccount, this));
		connect (&accounts,
				&AccountsManager::accountRemoved,
				this,
				&BookmarksManagerDialog::RemoveAccount);

		on_AccountBox__currentIndexChanged (Ui_.AccountBox_->currentIndex ());
	}

	bool BookmarksManagerDialog::FocusOn (IAccount *acc)
	{
		const auto& accVar = QVariant::fromValue (Util::TrackingPointer<IAccount> { acc });

		for (int i = 0; i < Ui_.AccountBox_->count (); ++i)
			if (Ui_.AccountBox_->itemData (i) == accVar)
			{
				Ui_.AccountBox_->setCurrentIndex (i);
				on_AccountBox__currentIndexChanged (i);
				return true;
			}

		return false;
	}

	namespace
	{
		QVariantMap GetIdentifyingData (QObject *entryObj)
		{
			const auto mucEntry = qobject_cast<IMUCEntry*> (entryObj);
			if (!mucEntry)
			{
				qWarning () << Q_FUNC_INFO
						<< "object doesn't implement IMUCEntry"
						<< entryObj;
				return {};
			}

			return mucEntry->GetIdentifyingData ();
		}
	}

	void BookmarksManagerDialog::SuggestSaving (QObject *entryObj)
	{
		const auto entry = qobject_cast<ICLEntry*> (entryObj);
		if (!entry)
		{
			qWarning () << "object doesn't implement ICLEntry" << entryObj;
			return;
		}

		const bool found = FocusOn (entry->GetParentAccount ());

		if (!found)
		{
			qWarning () << "unable to find parent protocol for entry" << entryObj << entry->GetGlobalStrongestId ();
			return;
		}

		const auto& data = GetIdentifyingData (entryObj);
		if (data.isEmpty ())
		{
			qWarning () << "empty identifying data returned by" << entryObj;
			return;
		}

		AddBookmark (data);
	}

	void BookmarksManagerDialog::on_AccountBox__currentIndexChanged (int index)
	{
		CurrentAccount_ = Ui_.AccountBox_->itemData (index).value<Util::TrackingPointer<IAccount>> ();

		for (const auto button : { Ui_.AddButton_, Ui_.ModifyButton_, Ui_.RemoveButton_, Ui_.MoveUp_, Ui_.MoveDown_ })
			button->setEnabled (static_cast<bool> (CurrentAccount_));

		ReloadModel ();
	}

	void BookmarksManagerDialog::handleBookmarksChanged ()
	{
		if (CurrentAccount_ && sender () == CurrentAccount_->GetQObject ())
			ReloadModel ();
	}

	void BookmarksManagerDialog::AddAccount (IAccount& account)
	{
		if (!qobject_cast<IMUCProtocol*> (account.GetParentProtocol ()) ||
				!qobject_cast<ISupportBookmarks*> (account.GetQObject ()))
			return;

		Ui_.AccountBox_->addItem (account.GetAccountName (),
				QVariant::fromValue (Util::TrackingPointer<IAccount> { account }));

		connect (account.GetQObject (),
				SIGNAL (bookmarksChanged ()),
				this,
				SLOT (handleBookmarksChanged ()));
	}

	void BookmarksManagerDialog::RemoveAccount (IAccount& account)
	{
		for (int i = 0; i < Ui_.AccountBox_->count (); ++i)
			if (Ui_.AccountBox_->itemData (i).value<Util::TrackingPointer<IAccount>> ().UnsafeGet () == &account)
			{
				Ui_.AccountBox_->removeItem (i);
				return;
			}
	}

	void BookmarksManagerDialog::Save ()
	{
		if (!CurrentAccount_)
		{
			qWarning () << Q_FUNC_INFO
					<< "no current account";
			return;
		}

		QVariantList datas;
		for (int i = 0; i < BMModel_->rowCount (); ++i)
			datas << BMModel_->item (i)->data ();

		qobject_cast<ISupportBookmarks*> (CurrentAccount_->GetQObject())->SetBookmarkedMUCs (datas);

		ReloadModel ();
	}

	QStandardItem* BookmarksManagerDialog::GetSelectedItem () const
	{
		const QModelIndex& currentIdx = Ui_.BookmarksTree_->currentIndex ();
		if (!currentIdx.isValid ())
			return 0;

		QStandardItem *item = BMModel_->itemFromIndex (currentIdx);
		if (!item)
			qWarning () << Q_FUNC_INFO
					<< "null item for index"
					<< currentIdx;

		return item;
	}

	QStandardItem* BookmarksManagerDialog::FindItem (const QVariantMap& data) const
	{
		for (int i = 0; i < BMModel_->rowCount (); ++i)
			if (const auto item = BMModel_->item (i);
				item->data ().toMap () == data)
				return item;

		return nullptr;
	}

	void BookmarksManagerDialog::ReloadModel ()
	{
		BMModel_->clear ();
		if (!CurrentAccount_)
			return;

		const auto supBms = qobject_cast<ISupportBookmarks*> (CurrentAccount_->GetQObject ());
		for (const auto& var : supBms->GetBookmarkedMUCs ())
		{
			const auto& map = var.toMap ();
			const auto& name = map.value ("HumanReadableName").toString ();
			if (name.isEmpty ())
				continue;

			const auto item = new QStandardItem (name);
			item->setData (var);
			BMModel_->appendRow (item);
		}
	}

	Util::ContextTask<void> BookmarksManagerDialog::AddBookmark (QVariantMap initialData)
	{
		co_await Util::AddContext { CoroContext_ };

		const auto account = CurrentAccount_;
		BookmarkEditDialog editDia { initialData, &*account, this };
		editDia.setWindowTitle (tr ("Add bookmark for account %1")
					.arg (account->GetAccountName ()));
		if (co_await Util::Dialogs::Exec (editDia) != QDialog::Accepted || account != CurrentAccount_)
			co_return;

		const auto& data = editDia.GetIdentifyingData ();
		const auto item = new QStandardItem (data.value ("HumanReadableName").toString ());
		item->setData (data);
		BMModel_->appendRow (item);

		Save ();
	}

	Util::ContextTask<void> BookmarksManagerDialog::RemoveBookmark ()
	{
		co_await Util::AddContext { CoroContext_ };

		const auto selected = GetSelectedItem ();
		if (!selected)
			co_return;

		const auto account = CurrentAccount_;
		const auto data = selected->data ().toMap ();

		const auto& text = Util::PlainTextString { tr ("Are you sure you want to delete the bookmark %1?") }
				.Arg (Util::Name (data.value ("HumanReadableName").toString ()));
		if (!co_await Util::Dialogs::Confirm (this, "LeechCraft", text) || account != CurrentAccount_)
			co_return;

		if (const auto item = FindItem (data))
		{
			BMModel_->removeRow (item->row ());
			Save ();
		}
	}

	Util::ContextTask<void> BookmarksManagerDialog::ModifyBookmark ()
	{
		co_await Util::AddContext { CoroContext_ };

		const auto selected = GetSelectedItem ();
		if (!selected)
			co_return;

		const auto account = CurrentAccount_;
		const auto sourceData = selected->data ().toMap ();

		BookmarkEditDialog editDia { sourceData, &*account, this };
		editDia.setWindowTitle (tr ("Edit bookmark for account %1")
					.arg (account->GetAccountName ()));
		if (co_await Util::Dialogs::Exec (editDia) != QDialog::Accepted || account != CurrentAccount_)
			co_return;

		const auto& data = editDia.GetIdentifyingData ();
		if (data == sourceData)
			co_return;

		const auto item = FindItem (sourceData);
		if (!item)
		{
			const auto& pattern = tr ("Unable to modify %1: the bookmark has been changed or removed in the meantime.");
			const auto& text = Util::PlainTextString { pattern }
					.Arg (Util::Name (sourceData.value ("HumanReadableName").toString ()));
			Util::Dialogs::ShowMessageBox (QMessageBox::Warning, this, "LeechCraft", text);
			co_return;
		}

		item->setText (data.value ("HumanReadableName").toString ());
		item->setData (data);

		Save ();
	}

	void BookmarksManagerDialog::on_MoveUp__released ()
	{
		const auto selected = GetSelectedItem ();
		if (!selected)
			return;

		const int row = selected->row ();
		if (row <= 0)
			return;

		auto items = BMModel_->takeRow (row);
		BMModel_->insertRow (row - 1, items);

		Save ();
	}

	void BookmarksManagerDialog::on_MoveDown__released ()
	{
		const auto selected = GetSelectedItem ();
		if (!selected)
			return;

		const int row = selected->row ();
		if (row >= BMModel_->rowCount () - 1)
			return;

		auto items = BMModel_->takeRow (row + 1);
		BMModel_->insertRow (row, items);

		Save ();
	}
}
}
