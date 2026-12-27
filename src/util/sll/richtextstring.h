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
#include <optional>
#include <string_view>
#include <utility>
#include <QList>
#include <QString>
#include "sllconfig.h"
#include "ctstring.h"

class QUrl;

namespace LC::Util
{
	class RichTextString;

	/** @brief A text to be shown as it is.
	 */
	struct PlainTextString
	{
		QString Text_;

		PlainTextString () = default;

		explicit PlainTextString (QString text)
		: Text_ { std::move (text) }
		{
		}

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
		static PlainTextString Deserialize (const QString& serialized) { return PlainTextString { serialized }; }

		UTIL_SLL_API QString ToHtml () const;

		/** @brief The text, for a receiver that reads `&` as a mnemonic marker.
		 */
		UTIL_SLL_API QString ToActionText () const;

		template<std::convertible_to<RichTextString>... Args>
		auto Arg (const Args&... args) const;

		friend PlainTextString operator+ (const PlainTextString& left, const PlainTextString& right)
		{
			return PlainTextString { left.Text_ + right.Text_ };
		}

		friend PlainTextString operator+ (const PlainTextString& text, std::same_as<char> auto ch)
		{
			return PlainTextString { text.Text_ + ch };
		}

		friend PlainTextString operator+ (std::same_as<char> auto ch, const PlainTextString& text)
		{
			return PlainTextString { ch + text.Text_ };
		}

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
	UTIL_SLL_API RichTextString UnlinesMaybe (const QList<std::optional<RichTextString>>& lines);

	UTIL_SLL_API RichTextString Join (const RichTextString& separator, const QList<RichTextString>& parts);

	namespace detail
	{
		template<size_t N, typename Char>
		constexpr bool LooksLikeMarkup (const CtString<N, Char>& str) noexcept
		{
			const auto isLetter = [] (Char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); };
			const auto isDigit = [] (Char ch) { return ch >= '0' && ch <= '9'; };

			const auto startsTag = [&] (size_t pos)
			{
				if (str [pos] != '<' || pos + 1 == N)
					return false;

				const auto next = str [pos + 1];
				return isLetter (next) || next == '/' || next == '!';
			};

			const auto startsEntity = [&] (size_t pos)
			{
				if (str [pos] != '&')
					return false;

				auto end = pos + 1;
				if (end < N && str [end] == '#')
					++end;
				const auto nameStart = end;
				while (end < N && (isLetter (str [end]) || isDigit (str [end])))
					++end;
				return end > nameStart && end < N && str [end] == ';';
			};

			for (size_t pos = 0; pos < N; ++pos)
				if (startsTag (pos) || startsEntity (pos))
					return true;
			return false;
		}

		template<size_t N, typename Char>
		constexpr CtString<N, char> ToPrintableAscii (const CtString<N, Char>& str) noexcept
		{
			CtString<N, char> result;
			for (size_t i = 0; i < N; ++i)
				result [i] = str [i] >= ' ' && str [i] <= '~' ? static_cast<char> (str [i]) : '?';
			return result;
		}

		template<CtString Str>
		constexpr auto MarkupMessage = "markup in a plain text literal: "_ct + ToPrintableAscii (Str);
	}
}

namespace LC
{
	/** @brief A `PlainTextString` literal, rejected at compile time if it looks like markup.
	 */
	template<Util::CtString S>
	Util::PlainTextString operator""_pts () noexcept
	{
		static_assert (!Util::detail::LooksLikeMarkup (S),
				std::string_view { Util::detail::MarkupMessage<S> });
		return Util::PlainTextString { Util::ToString<S> () };
	}
}
