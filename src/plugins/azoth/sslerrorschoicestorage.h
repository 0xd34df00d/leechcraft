/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QList>
#include <QSslError>
#include <util/db/closingdb.h>
#include <util/db/oral/oralfwd.h>

namespace LC
{
namespace Azoth
{
	class AccountId;

	class SslErrorsChoiceStorage
	{
	public:
		struct Record;
	private:
		Util::ClosingDB DB_;

		Util::oral::ObjectInfo_ptr<Record> AdaptedRecord_;
	public:
		SslErrorsChoiceStorage ();
		~SslErrorsChoiceStorage ();

		QList<QSslError> GetAccepted (const AccountId&) const;
		void Accept (const AccountId&, const QList<QSslError>&);
	};
}
}
