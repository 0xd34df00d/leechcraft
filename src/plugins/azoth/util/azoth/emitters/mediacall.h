/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QIODevice>
#include <interfaces/azoth/imediacall.h>
#include "../azothutilconfig.h"

namespace LC::Azoth::Emitters
{
	class AZOTH_UTIL_API MediaCall final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;
	signals:
		void stateChanged (LC::Azoth::IMediaCall::State);
		void audioModeChanged (QIODeviceBase::OpenMode);
		void readFormatChanged ();
		void writeFormatChanged ();
	};
}
