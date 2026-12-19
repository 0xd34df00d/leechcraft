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
}
