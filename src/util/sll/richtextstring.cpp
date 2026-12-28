/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "richtextstring.h"
#include <QUrl>
#include "qtutil.h"

namespace LC::Util
{
	QString PlainTextString::ToHtml () const
	{
		return RichTextString { *this }.ToHtml ();
	}

	QString PlainTextString::ToActionText () const
	{
		auto text = Text_;
		text.replace (u'&', "&&"_ql);
		return text;
	}

	namespace
	{
		constexpr char16_t LineTabulation = u'\v';
		constexpr char16_t NextLine = u'\u0085';

		bool IsLineBreak (QChar ch)
		{
			switch (ch.unicode ())
			{
			case QChar::LineFeed:
			case LineTabulation:
			case QChar::FormFeed:
			case QChar::CarriageReturn:
			case NextLine:
			case QChar::LineSeparator:
			case QChar::ParagraphSeparator:
				return true;
			default:
				return false;
			}
		}

		QString ToMarkup (const QString& plain)
		{
			const auto& escaped = plain.toHtmlEscaped ();

			QString markup;
			markup.reserve (escaped.size ());
			auto startsLine = false;
			for (auto pos = escaped.cbegin (); pos != escaped.cend (); ++pos)
			{
				const auto next = pos + 1;

				if (!IsLineBreak (*pos))
				{
					const auto isLostInRichText = *pos == QChar::Space &&
							(startsLine || (next != escaped.cend () && *next == QChar::Space));
					if (isLostInRichText)
						markup += "&nbsp;"_ql;
					else
						markup += *pos;
					startsLine = false;
					continue;
				}

				markup += "<br/>"_ql;
				startsLine = true;

				if (*pos == QChar::CarriageReturn && next != escaped.cend () && *next == QChar::LineFeed)
					pos = next;
			}
			return markup;
		}
	}

	RichTextString::RichTextString (const PlainTextString& plain)
	: Html_ { ToMarkup (plain.Text_) }
	{
	}

	RichTextString Name (QString name)
	{
		name = std::move (name).simplified ();
		return name.isEmpty () ? RichTextString {} : RichTextString { "<i>"_qs + ToMarkup (name) + "</i>"_qs };
	}

	RichTextString Name (const PlainTextString& name)
	{
		return Name (name.Text_);
	}

	RichTextString SingleLine (const PlainTextString& text)
	{
		return RichTextString { ToMarkup (text.Text_.simplified ()) };
	}

	RichTextString Link (const QUrl& url)
	{
		const auto& href = QString::fromUtf8 (url.toEncoded ()).toHtmlEscaped ();
		return RichTextString { R"(<a href="%1">%2</a>)"_qs.arg (href, ToMarkup (url.toString ())) };
	}

	RichTextString List (const QList<RichTextString>& items, ListKind kind)
	{
		if (items.isEmpty ())
			return {};

		const auto isOrdered = kind == ListKind::Ordered;
		auto html = isOrdered ? "<ol>"_qs : "<ul>"_qs;
		for (const auto& item : items)
			html += "<li>"_qs + item.ToHtml () + "</li>"_qs;
		html += isOrdered ? "</ol>"_qs : "</ul>"_qs;
		return RichTextString { html };
	}

	RichTextString Unlines (const QList<RichTextString>& lines)
	{
		QString html;
		for (const auto& line : lines)
			if (!line.IsEmpty ())
				html += "<div>"_qs + line.ToHtml () + "</div>"_qs;
		return RichTextString { html };
	}

	RichTextString UnlinesMaybe (const QList<std::optional<RichTextString>>& lines)
	{
		QList<RichTextString> nonEmptyLines;
		for (const auto& line : lines)
			if (line)
				nonEmptyLines << *line;
		return Unlines (nonEmptyLines);
	}

	RichTextString Join (const RichTextString& separator, const QList<RichTextString>& parts)
	{
		QStringList htmls;
		for (const auto& part : parts)
			if (!part.IsEmpty ())
				htmls << part.ToHtml ();
		return RichTextString { htmls.join (separator.ToHtml ()) };
	}
}
