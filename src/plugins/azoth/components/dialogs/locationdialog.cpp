/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "locationdialog.h"
#include <QUrl>

namespace LC
{
namespace Azoth
{
	LocationDialog::LocationDialog (QWidget *parent)
	: QDialog (parent)
	{
		Ui_.setupUi (this);

		Ui_.Timestamp_->setTimeZone (QTimeZone::utc ());
		Ui_.Timestamp_->setDateTime (QDateTime::currentDateTime ());
	}

	namespace
	{
		std::optional<double> GetNumber (const QCheckBox *isSet, const QDoubleSpinBox *box)
		{
			return isSet->isChecked () ? std::optional { box->value () } : std::nullopt;
		}

		Util::PlainTextString GetText (const QLineEdit *edit)
		{
			return Util::PlainTextString { edit->text () };
		}

		void SetNumber (QCheckBox *isSet, QDoubleSpinBox *box, const std::optional<double>& value)
		{
			isSet->setChecked (value.has_value ());
			box->setValue (value.value_or (0));
		}
	}

	LocationInfo LocationDialog::GetInfo () const
	{
		return
		{
			.Accuracy_ = GetNumber (Ui_.SetAccuracy_, Ui_.Accuracy_),
			.Altitude_ = GetNumber (Ui_.SetAltitude_, Ui_.Altitude_),
			.Area_ = GetText (Ui_.Area_),
			.Bearing_ = GetNumber (Ui_.SetBearing_, Ui_.Bearing_),
			.Building_ = GetText (Ui_.Building_),
			.Country_ = GetText (Ui_.Country_),
			.CountryCode_ = GetText (Ui_.CountryCode_),
			.Datum_ = GetText (Ui_.Datum_),
			.Description_ = GetText (Ui_.Description_),
			.Floor_ = GetText (Ui_.Floor_),
			.Latitude_ = GetNumber (Ui_.SetLatitude_, Ui_.Latitude_),
			.Locality_ = GetText (Ui_.Locality_),
			.Longitude_ = GetNumber (Ui_.SetLongitude_, Ui_.Longitude_),
			.PostalCode_ = GetText (Ui_.PostalCode_),
			.Region_ = GetText (Ui_.Region_),
			.Room_ = GetText (Ui_.Room_),
			.Speed_ = GetNumber (Ui_.SetSpeed_, Ui_.Speed_),
			.Street_ = GetText (Ui_.Street_),
			.Text_ = GetText (Ui_.Text_),
			.Timestamp_ = { Ui_.SetTimestamp_->isChecked () ? std::optional { Ui_.Timestamp_->dateTime () } : std::nullopt },
			.Uri_ = QUrl::fromUserInput (Ui_.URL_->text ()),
		};
	}

	void LocationDialog::SetInfo (const std::optional<LocationInfo>& maybeInfo)
	{
		const auto info = maybeInfo.value_or ({});

		SetNumber (Ui_.SetAccuracy_, Ui_.Accuracy_, info.Accuracy_);
		SetNumber (Ui_.SetAltitude_, Ui_.Altitude_, info.Altitude_);
		Ui_.Area_->setText (info.Area_.GetPlainText ());
		SetNumber (Ui_.SetBearing_, Ui_.Bearing_, info.Bearing_);
		Ui_.Building_->setText (info.Building_.GetPlainText ());
		Ui_.Country_->setText (info.Country_.GetPlainText ());
		Ui_.CountryCode_->setText (info.CountryCode_.GetPlainText ());
		Ui_.Datum_->setText (info.Datum_.GetPlainText ());
		Ui_.Description_->setText (info.Description_.GetPlainText ());
		Ui_.Floor_->setText (info.Floor_.GetPlainText ());
		SetNumber (Ui_.SetLatitude_, Ui_.Latitude_, info.Latitude_);
		Ui_.Locality_->setText (info.Locality_.GetPlainText ());
		SetNumber (Ui_.SetLongitude_, Ui_.Longitude_, info.Longitude_);
		Ui_.PostalCode_->setText (info.PostalCode_.GetPlainText ());
		Ui_.Region_->setText (info.Region_.GetPlainText ());
		Ui_.Room_->setText (info.Room_.GetPlainText ());
		SetNumber (Ui_.SetSpeed_, Ui_.Speed_, info.Speed_);
		Ui_.Street_->setText (info.Street_.GetPlainText ());
		Ui_.Text_->setText (info.Text_.GetPlainText ());
		Ui_.URL_->setText (info.Uri_.toString ());
	}
}
}
