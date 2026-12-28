/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "namhandler.h"
#include <QNetworkAccessManager>
#include <QAuthenticator>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QUrl>
#include <util/sll/qtutil.h>
#include <util/sll/richtextstring.h>
#include <util/sll/util.h>
#include <util/sll/visitor.h>
#include <util/threads/coro/context.h>
#include <util/threads/coro/signal.h>
#include "authenticationdialog.h"

namespace LC::NamAuth
{
	namespace
	{
		QString GetContext (const QUrl& url)
		{
			auto root = url.adjusted (QUrl::RemoveUserInfo | QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment);
			if (root.port () == (root.scheme () == "https"_ql ? 443 : 80))
				root.setPort (-1);
			return root.toString ();
		}

		QString GetAddress (const QNetworkProxy& proxy)
		{
			return u"%1:%2"_qsv.arg (proxy.hostName (), QString::number (proxy.port ()));
		}

		QString GetContext (const QNetworkProxy& proxy)
		{
			const auto kind = proxy.type () == QNetworkProxy::Socks5Proxy ? "socks5"_ql : "http"_ql;
			return u"proxy-%1://%2"_qsv.arg (kind, GetAddress (proxy));
		}
	}

	NamHandler::NamHandler (QNetworkAccessManager& nam)
	{
		connect (&nam,
				&QNetworkAccessManager::authenticationRequired,
				this,
				[this] (QNetworkReply *reply, QAuthenticator *auth)
				{
					DoCommonAuth (reply->url (), { auth->user (), auth->password () }, auth);
				});
		connect (&nam,
				&QNetworkAccessManager::proxyAuthenticationRequired,
				this,
				[this] (const QNetworkProxy& proxy, QAuthenticator *auth)
				{
					// Qt's SOCKS5 engine passes a blank authenticator every time and keeps what it tried in the proxy.
					const auto& refused = proxy.type () == QNetworkProxy::Socks5Proxy ?
							Credentials { proxy.user (), proxy.password () } :
							Credentials { auth->user (), auth->password () };
					DoCommonAuth (proxy, refused, auth);
				});
	}

	void NamHandler::DoCommonAuth (const Asker& asker, const Credentials& refused, QAuthenticator *authen)
	{
		const auto& realm = authen->realm ();
		const auto& context = Util::Visit (asker, [] (const auto& who) { return GetContext (who); });
		// a null string is stored as SQL NULL, which no lookup matches
		const Site site { realm.isNull () ? ""_qs : realm, context };

		if (const auto maybeKnown = GetCredentials (site);
			maybeKnown && (maybeKnown->Login_ != refused.Login_ || maybeKnown->Password_ != refused.Password_))
		{
			authen->setUser (maybeKnown->Login_);
			authen->setPassword (maybeKnown->Password_);
			return;
		}

		if (!OpenQuestions_.contains (site) && !Declined_.contains (site))
			Ask (site, asker, refused);
	}

	std::optional<SQLStorageBackend::AuthRecord> NamHandler::GetCredentials (const Site& site) const
	{
		if (const auto pos = SessionCredentials_.find (site);
			pos != SessionCredentials_.end ())
			return *pos;

		return SB_.GetAuth (site.Realm_, site.Context_);
	}

	Util::ContextTask<void> NamHandler::Ask (Site site, Asker asker, Credentials refused)
	{
		co_await Util::AddContext { CoroContext_ };

		OpenQuestions_ << site;
		const auto guard = Util::MakeScopeGuard ([this, site] { OpenQuestions_.remove (site); });

		const auto& question = Util::Visit (asker,
				[] (const QUrl& url)
				{
					return Util::PlainTextString { tr ("%1 requires authentication.") }
							.Arg (Util::Name (GetContext (url)));
				},
				[] (const QNetworkProxy& proxy)
				{
					const auto& pattern = proxy.type () == QNetworkProxy::Socks5Proxy ?
							tr ("The SOCKS5 proxy %1 requires authentication.") :
							tr ("The HTTP proxy %1 requires authentication.");
					return Util::PlainTextString { pattern }.Arg (Util::Name (GetAddress (proxy)));
				});
		const auto& realm = Util::Name (site.Realm_);
		const auto& saying = realm.IsEmpty () ?
				Util::RichTextString {} :
				Util::PlainTextString { tr ("It says: %1.") }.Arg (realm);

		std::optional<AuthenticationDialog::Refused> maybeRefused;
		if (!refused.Login_.isEmpty () || !refused.Password_.isEmpty ())
		{
			const auto maybeSaved = SB_.GetAuth (site.Realm_, site.Context_);
			maybeRefused = AuthenticationDialog::Refused
			{
				.Login_ = refused.Login_,
				.Password_ = refused.Password_,
				.Saved_ = maybeSaved &&
						maybeSaved->Login_ == refused.Login_ &&
						maybeSaved->Password_ == refused.Password_,
			};
		}

		AuthenticationDialog dia { Util::Unlines ({ question, saying }), maybeRefused };
		dia.show ();
		co_await Util::Signal { dia, &QDialog::finished };

		const auto maybeAnswer = dia.GetAnswer ();
		if (!maybeAnswer)
			co_return;

		Util::Visit (*maybeAnswer,
				[&] (const AuthenticationDialog::Provided& provided)
				{
					const SQLStorageBackend::AuthRecord record
					{
						.RealmName_ = site.Realm_,
						.Context_ = site.Context_,
						.Login_ = provided.Login_,
						.Password_ = provided.Password_,
					};
					SessionCredentials_ [site] = record;
					if (provided.Save_)
						SB_.SetAuth (record);
				},
				[&] (AuthenticationDialog::Declined) { Declined_ << site; });
	}
}
