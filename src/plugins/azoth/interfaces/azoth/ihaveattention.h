/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <util/sll/richtextstring.h>
#include <util/azoth/emitters/attention.h>

namespace LC
{
namespace Azoth
{
	/** @brief Interface for entries supporting attention requests.
	 *
	 * Entries implementing this interface should, of course, implement
	 * plain ICLEntry as well.
	 *
	 * @sa ICLEntry
	 */
	class IHaveAttention
	{
	protected:
		Emitters::Attention AttentionEmitter_;

		virtual ~IHaveAttention () = default;
	public:
		Emitters::Attention& GetAttentionEmitter () { return AttentionEmitter_; }

		/** @brief Requests attention of the user behind this entry.
		 *
		 * This method, if called, should send request for attention to
		 * this entry, if supported by the protocol. An optional text
		 * message may be added to the attention request.
		 *
		 * If variant is an empty string, the variant with the highest
		 * priority should be used.
		 *
		 * @param[in] text Optional accompanying text.
		 * @param[in] variant The entry variant to buzz, or a null
		 * string for variant with highest priority.
		 *
		 * @sa Emitters::Attention::attentionDrawn()
		 */
		virtual void DrawAttention (const Util::PlainTextString& text, const QString& variant) = 0;
	};
}
}

Q_DECLARE_INTERFACE (LC::Azoth::IHaveAttention,
		"org.LeechCraft.Azoth.IHaveAttention/1.0")
