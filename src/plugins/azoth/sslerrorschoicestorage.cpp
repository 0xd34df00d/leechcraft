/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "sslerrorschoicestorage.h"
#include <stdexcept>
#include <QDir>
#include <QSqlError>
#include <QSslCertificate>
#include <util/sys/paths.h>
#include <util/db/util.h>
#include <util/db/dblock.h>
#include <util/db/oral/oral.h>
#include <util/sll/prelude.h>
#include "util/azoth/entryidoral.h"

namespace LC
{
namespace Azoth
{
	struct SslErrorsChoiceStorage::Record
	{
		AccountId AccountId_;
		QSslError::SslError Error_;
		QByteArray Certificate_;

		using Constraints = Util::oral::Constraints<
				Util::oral::PrimaryKey<&Record::AccountId_, &Record::Error_, &Record::Certificate_>
			>;

		constexpr static auto ClassName = "AcceptedSslErrors"_ct;
	};
}
}

ORAL_ADAPT_STRUCT (LC::Azoth::SslErrorsChoiceStorage::Record,
		AccountId_,
		Error_,
		Certificate_)

namespace LC
{
namespace Azoth
{
	SslErrorsChoiceStorage::SslErrorsChoiceStorage ()
	: DB_ { "QSQLITE", Util::GenConnectionName ("org.LeechCraft.Azoth.SslErrors") }
	{
		const auto& dbDir = Util::GetUserDir (Util::UserDir::LC, "azoth");
		DB_->setDatabaseName (dbDir.filePath ("sslerrors.db"));
		if (!DB_->open ())
		{
			qWarning () << Q_FUNC_INFO
					<< "cannot open the database";
			Util::DBLock::DumpError (DB_->lastError ());
			throw std::runtime_error { "Cannot create database" };
		}

		Util::RunTextQuery (DB_, "PRAGMA synchronous = NORMAL;");
		Util::RunTextQuery (DB_, "PRAGMA journal_mode = WAL;");

		// the choices of the earlier versions, remembered by the error's code alone
		// TODO drop this Jun 2027
		Util::RunTextQuery (DB_, "DROP TABLE IF EXISTS SslErrors;");

		AdaptedRecord_ = Util::oral::AdaptPtr<Record> (DB_);
	}

	SslErrorsChoiceStorage::~SslErrorsChoiceStorage () = default;

	namespace sph = Util::oral::sph;

	namespace
	{
		// a null byte array is stored as NULL, and a primary key takes any number of equal rows with a NULL
		QByteArray ToStoredDer (const QSslCertificate& cert)
		{
			const auto& der = cert.toDer ();
			return der.isNull () ? QByteArray { "" } : der;
		}
	}

	QList<QSslError> SslErrorsChoiceStorage::GetAccepted (const AccountId& id) const
	{
		return Util::Map (AdaptedRecord_->Select (sph::f<&Record::AccountId_> == id),
				[] (const Record& record)
				{
					return QSslError { record.Error_, QSslCertificate { record.Certificate_, QSsl::Der } };
				});
	}

	void SslErrorsChoiceStorage::Accept (const AccountId& id, const QList<QSslError>& errors)
	{
		for (const auto& error : errors)
			AdaptedRecord_->Insert ({ id, error.error (), ToStoredDer (error.certificate ()) },
					Util::oral::InsertAction::Ignore);
	}
}
}
