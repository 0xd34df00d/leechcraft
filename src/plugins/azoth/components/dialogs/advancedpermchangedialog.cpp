/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "advancedpermchangedialog.h"
#include <util/gui/util.h>
#include <util/sll/richtextstring.h>
#include "interfaces/azoth/iclentry.h"
#include "interfaces/azoth/imucperms.h"

namespace LC
{
namespace Azoth
{
	AdvancedPermChangeDialog::AdvancedPermChangeDialog (const QList<ICLEntry*>& entries,
			const QByteArray& permClass, const QByteArray& perm, QWidget *parent)
	: QDialog (parent)
	{
		Ui_.setupUi (this);

		QList<Util::RichTextString> names;
		for (const auto entry : entries)
			names << Util::Name (entry->GetEntryName ());

		auto perms = qobject_cast<IMUCPerms*> (entries.front ()->GetParentCLEntryObject ());
		const auto& text = Util::PlainTextString { tr ("Set %1 to %2 for %3") }
				.Arg (perms->GetUserString (permClass),
						perms->GetUserString (perm),
						Util::FormatHumanReadableList (names));
		Ui_.NameLabel_->setTextFormat (Qt::RichText);
		Ui_.NameLabel_->setText (text.ToHtml ());
	}

	QString AdvancedPermChangeDialog::GetReason () const
	{
		return Ui_.Reason_->text ();
	}

	bool AdvancedPermChangeDialog::IsGlobal () const
	{
		return Ui_.ChangeGlobally_->checkState () == Qt::Checked;
	}
}
}
