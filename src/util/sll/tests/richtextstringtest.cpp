/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "richtextstringtest.h"
#include <QTest>
#include <ctstring.h>
#include <qtutil.h>
#include <richtextstring.h>

QTEST_APPLESS_MAIN (LC::Util::RichTextStringTest)

namespace LC::Util
{
	void RichTextStringTest::testPlainLiteral ()
	{
		QCOMPARE ("%1 <%2>"_pts, PlainTextString { "%1 <%2>" });
		QCOMPARE (u"« %1 »"_pts, PlainTextString { QString::fromUtf8 ("« %1 »") });
	}

	void RichTextStringTest::testMarkupDetection ()
	{
		using detail::LooksLikeMarkup;

		QVERIFY (LooksLikeMarkup ("<em>"_ct));
		QVERIFY (LooksLikeMarkup ("%1</em>"_ct));
		QVERIFY (LooksLikeMarkup ("<br/>"_ct));
		QVERIFY (LooksLikeMarkup ("<a href='"_ct));
		QVERIFY (LooksLikeMarkup ("<!-- "_ct));
		QVERIFY (LooksLikeMarkup (u"<EM>"_ct));
		QVERIFY (LooksLikeMarkup ("&nbsp;"_ct));
		QVERIFY (LooksLikeMarkup ("%1&amp;%2"_ct));
		QVERIFY (LooksLikeMarkup ("&#160;"_ct));
		QVERIFY (LooksLikeMarkup ("&#xa0;"_ct));
		QVERIFY (LooksLikeMarkup (u"&lt;"_ct));

		QVERIFY (!LooksLikeMarkup (""_ct));
		QVERIFY (!LooksLikeMarkup (" ("_ct));
		QVERIFY (!LooksLikeMarkup ("<"_ct));
		QVERIFY (!LooksLikeMarkup (" <"_ct));
		QVERIFY (!LooksLikeMarkup ("%1 <%2>"_ct));
		QVERIFY (!LooksLikeMarkup ("a < b > c"_ct));
		QVERIFY (!LooksLikeMarkup ("<3"_ct));
		QVERIFY (!LooksLikeMarkup ("&"_ct));
		QVERIFY (!LooksLikeMarkup ("R&D"_ct));
		QVERIFY (!LooksLikeMarkup (" & "_ct));
		QVERIFY (!LooksLikeMarkup ("&;"_ct));
		QVERIFY (!LooksLikeMarkup ("&#;"_ct));
		QVERIFY (!LooksLikeMarkup ("&amp"_ct));
		QVERIFY (!LooksLikeMarkup (u"« %1 »"_ct));
	}

	void RichTextStringTest::testPlainToMarkup_data ()
	{
		QTest::addColumn<QString> ("plain");
		QTest::addColumn<QString> ("markup");

		QTest::newRow ("empty") << QString {} << QString {};
		QTest::newRow ("single spaces") << "a b c"_qs << "a b c"_qs;
		QTest::newRow ("characters of markup") << "a < b & \"c\" > d"_qs << "a &lt; b &amp; &quot;c&quot; &gt; d"_qs;
		QTest::newRow ("spaces at the ends") << " a "_qs << " a "_qs;

		QTest::newRow ("two spaces") << "a  b"_qs << "a&nbsp; b"_qs;
		QTest::newRow ("three spaces") << "a   b"_qs << "a&nbsp;&nbsp; b"_qs;
		QTest::newRow ("leading run") << "  a"_qs << "&nbsp; a"_qs;
		QTest::newRow ("trailing run") << "a  "_qs << "a&nbsp; "_qs;
		QTest::newRow ("only spaces") << "   "_qs << "&nbsp;&nbsp; "_qs;

		QTest::newRow ("line break") << "a\nb"_qs << "a<br/>b"_qs;
		QTest::newRow ("CR LF") << "a\r\nb"_qs << "a<br/>b"_qs;
		QTest::newRow ("two line breaks") << "a\n\nb"_qs << "a<br/><br/>b"_qs;
		QTest::newRow ("space before a line break") << "a \nb"_qs << "a <br/>b"_qs;
		QTest::newRow ("space after a line break") << "a\n b"_qs << "a<br/>&nbsp;b"_qs;
		QTest::newRow ("indented line") << "a\n    b"_qs << "a<br/>&nbsp;&nbsp;&nbsp; b"_qs;
	}

	void RichTextStringTest::testPlainToMarkup ()
	{
		QFETCH (QString, plain);
		QFETCH (QString, markup);

		QCOMPARE (RichTextString { PlainTextString { plain } }.ToHtml (), markup);
	}
}
