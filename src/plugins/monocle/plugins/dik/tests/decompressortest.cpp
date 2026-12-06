/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "decompressortest.h"
#include <QTest>
#include <util/sll/qtutil.h>
#include "../decompressor.h"

QTEST_APPLESS_MAIN (LC::Monocle::Dik::DecompressorTest)

namespace LC::Monocle::Dik
{
	void DecompressorTest::testRle ()
	{
		QFETCH (QByteArray, compressed);
		QFETCH (QByteArray, text);

		const auto rle = Decompressor::Create (Decompressor::Type::RLE, nullptr);
		QCOMPARE ((*rle) (compressed), text);
	}

	void DecompressorTest::testRle_data ()
	{
		QTest::addColumn<QByteArray> ("compressed");
		QTest::addColumn<QByteArray> ("text");

		QTest::newRow ("empty") << QByteArray {} << QByteArray {};
		QTest::newRow ("plain bytes") << QByteArray::fromHex ("61 62 63") << "abc"_qba;
		QTest::newRow ("literal run") << QByteArray::fromHex ("03 616263") << "abc"_qba;
		QTest::newRow ("literal run of high bytes") << QByteArray::fromHex ("61 02 c3a9") << "aé"_qba;
		QTest::newRow ("space and character") << QByteArray::fromHex ("61 e2") << "a b"_qba;
		QTest::newRow ("backreference") << QByteArray::fromHex ("61 62 63 8018") << "abcabc"_qba;
		QTest::newRow ("overlapping backreference") << QByteArray::fromHex ("61 8008") << "aaaa"_qba;
		QTest::newRow ("longest backreference") << QByteArray::fromHex ("61 62 8017") << "abababababab"_qba;

		QTest::newRow ("literal run without its bytes") << QByteArray::fromHex ("61 02") << "a"_qba;
		QTest::newRow ("literal run one byte short") << QByteArray::fromHex ("61 02 62") << "a"_qba;
		QTest::newRow ("backreference without its second byte") << QByteArray::fromHex ("61 80") << "a"_qba;
		QTest::newRow ("zero distance") << QByteArray::fromHex ("61 8000 62") << "a"_qba;
		QTest::newRow ("distance past the output") << QByteArray::fromHex ("61 8010 62") << "a"_qba;
		QTest::newRow ("backreference before any output") << QByteArray::fromHex ("8008 61") << QByteArray {};
	}
}
