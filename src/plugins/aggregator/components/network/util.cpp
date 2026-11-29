/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "util.h"
#include <QNetworkRequest>
#include <QUrl>
#include <interfaces/core/icoreproxy.h>
#include <util/sll/qtutil.h>

namespace LC::Aggregator
{
	QNetworkRequest MakeRequest (const QUrl& url)
	{
		QNetworkRequest req { url };

		static const auto userAgent = "LC.Aggregator/%1 (+https://leechcraft.org/plugins-aggregator ; contact me at 0xd34df00d at gmail.com if you think this UA behaves badly )"_qs
				.arg (GetProxyHolder ()->GetVersion ())
				.toLatin1 ();
		req.setHeader (QNetworkRequest::UserAgentHeader, userAgent);

		return req;
	}

	QUrl FixupFeedScheme (QUrl url)
	{
		const auto& scheme = url.scheme ();
		constexpr auto feedMarker = "feed"_ql;
		constexpr auto itpcMarker = "itpc"_ql;
		if (scheme == feedMarker && url.host ().isEmpty ())
		{
			// feed:http://… kind of URLs
			return QUrl { url.toString ().sliced (feedMarker.size () + 1) };
		}

		if (scheme == feedMarker || scheme == itpcMarker)
			url.setScheme ("http"_qs);
		return url;
	}
}
