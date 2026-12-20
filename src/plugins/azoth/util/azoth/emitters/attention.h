/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/sll/richtextstring.h>
#include "../azothutilconfig.h"

namespace LC::Azoth::Emitters
{
	class AZOTH_UTIL_API Attention final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;
	signals:
		/** @brief Notifies about an attention request from the user behind this entry.
		 *
		 * @param text The optional text accompanying the request.
		 * @param variant The variant of the entry that requested our attention.
		 *
		 * @sa IHaveAttention::DrawAttention()
		 */
		void attentionDrawn (const Util::PlainTextString& text, const QString& variant);
	};
}
