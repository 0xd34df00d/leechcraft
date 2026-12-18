/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <compare>
#include <concepts>
#include <utility>
#include <QList>
#include <QString>
#include "sllconfig.h"

class QUrl;

namespace LC::Util
{
	class RichTextString;

	/** @brief A text to be shown as it is.
	 */
	struct PlainTextString
	{
		QString Text_;

		bool IsEmpty () const { return Text_.isEmpty (); }

		void Clear () { Text_.clear (); }

		QString GetPlainText () const { return Text_; }

		/** @brief The text, for a receiver that has no text type of its own yet.
		 */
		QString UnsafeUnwrap () const { return Text_; }

		/** @brief A string that `Deserialize()` turns back into an equal text.
		 */
		QString Serialize () const { return Text_; }

		/** @brief The text that `Serialize()` made `serialized` from.
		 */
		static PlainTextString Deserialize (const QString& serialized) { return { serialized }; }

		UTIL_SLL_API QString ToHtml () const;

		template<std::convertible_to<RichTextString>... Args>
		auto Arg (const Args&... args) const;

		int LocaleAwareCompare (const PlainTextString& other) const { return Text_.localeAwareCompare (other.Text_); }

		bool operator== (const PlainTextString&) const = default;
		auto operator<=> (const PlainTextString&) const = default;

		friend bool operator== (const PlainTextString& text, const QString& str) { return text.Text_ == str; }
		friend auto operator<=> (const PlainTextString& text, const QString& str) { return text.Text_ <=> str; }

		friend size_t qHash (const PlainTextString& text, size_t seed = 0) { return qHash (text.Text_, seed); }
	};

	/** @brief A text in Qt's rich text markup.
	 *
	 * Making one from a string states that the string already is markup,
	 * with whatever data it carries escaped. A `PlainTextString` converts
	 * to the markup showing it, line breaks included.
	 */
	class RichTextString
	{
		QString Html_;
	public:
		RichTextString () = default;

		explicit RichTextString (QString html)
		: Html_ { std::move (html) }
		{
		}

		UTIL_SLL_API explicit (false) RichTextString (const PlainTextString& plain);

		[[nodiscard]] bool IsEmpty () const { return Html_.isEmpty (); }

		void Clear () { Html_.clear (); }

		[[nodiscard]] QString ToHtml () const { return Html_; }

		bool operator== (const RichTextString&) const = default;
	};

	template<std::convertible_to<RichTextString>... Args>
	auto PlainTextString::Arg (const Args&... args) const
	{
		if constexpr ((std::same_as<PlainTextString, std::decay_t<Args>> && ...))
			return PlainTextString { Text_.arg (args.GetPlainText ()...) };
		else
			return RichTextString { ToHtml ().arg (RichTextString { args }.ToHtml ()...) };
	}

	UTIL_SLL_API RichTextString Name (const QString& name);
	UTIL_SLL_API RichTextString Name (const PlainTextString& name);

	UTIL_SLL_API RichTextString SingleLine (const PlainTextString& text);

	UTIL_SLL_API RichTextString Link (const QUrl& url);

	enum class ListKind
	{
		Ordered,
		Unordered,
	};

	UTIL_SLL_API RichTextString List (const QList<RichTextString>& items, ListKind kind = ListKind::Unordered);

	UTIL_SLL_API RichTextString Unlines (const QList<RichTextString>& lines);
}
