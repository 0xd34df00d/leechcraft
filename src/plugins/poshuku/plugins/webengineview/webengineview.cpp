/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "webengineview.h"
#include <QDir>
#include <QIcon>
#include <QNetworkAccessManager>
#include <QWebEngineProfile>
#include <QWebEngineProfileBuilder>
#include <util/network/customcookiejar.h>
#include <util/sll/qtutil.h>
#include <util/sys/paths.h>
#include <util/sys/sysinfo.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/poshuku/iproxyobject.h>
#include "customwebview.h"
#include "requestinterceptor.h"
#include "cookiessyncer.h"
#include "downloaditemhandler.h"
#include "icondatabase.h"
#include "lcschemehandler.h"

namespace LC::Poshuku::WebEngineView
{
	namespace
	{
		QString GetDefaultUserAgent (const QString& wkVer, const QString& chromeVer)
		{
#if defined (Q_OS_WIN32)
			const auto platform = "Windows";
#elif defined (Q_OS_MAC)
			const auto platform = "Macintosh";
#else
			const auto platform = "X11";
#endif

			const auto& osInfo = Util::SysInfo::GetOSInfo ();
			auto osVersion = osInfo.Flavour_;
			if (!osInfo.Arch_.isEmpty ())
				osVersion += " " + osInfo.Arch_;

			const auto& lcVersion = GetProxyHolder ()->GetVersion ();

			return "Mozilla/5.0 (%1; %2) AppleWebKit/%3 (KHTML, like Gecko) Leechcraft/%5 Chrome/%4 Safari/%3"_qs
					.arg (platform, osVersion, wkVer, chromeVer, lcVersion.section ('-', 0, 0));
		}
	}

	void Plugin::Init (ICoreProxy_ptr)
	{
		const auto& dataDir = Util::CreateIfNotExists ("data/poshuku/webengineview/profile"_qs);
		const auto& cacheDir = Util::GetUserDir (Util::UserDir::Cache, "poshuku/webengineview/profile"_qs);
		Profile_ = QWebEngineProfileBuilder {}
				.setPersistentStoragePath (dataDir.absolutePath ())
				.setCachePath (cacheDir.absolutePath ())
				.createProfile ("poshuku"_qs, this);

		const auto& uaParts = Profile_->httpUserAgent ().split (' ');
		auto getVer = [&uaParts] (const QString& marker)
		{
			return uaParts.filter (marker).value (0).section ('/', 1, 1);
		};
		const auto& wkVer = getVer ("AppleWebKit/"_qs);
		const auto& chromeVer = getVer ("Chrome/"_qs);
		Profile_->setHttpUserAgent (GetDefaultUserAgent (wkVer, chromeVer));

		Interceptor_ = std::make_shared<RequestInterceptor> ();
		Profile_->setUrlRequestInterceptor (Interceptor_.get ());

		LcSchemeHandler::Register (*Profile_);

		new DownloadItemHandler (Profile_);

		const auto cookieJar = GetProxyHolder ()->GetNetworkAccessManager ()->cookieJar ();
		new CookiesSyncer { qobject_cast<Util::CustomCookieJar*> (cookieJar), Profile_->cookieStore () };

		IconDB_ = std::make_shared<IconDatabase> ();
	}

	void Plugin::SecondInit ()
	{
	}

	void Plugin::Release ()
	{
		Profile_->setUrlRequestInterceptor (nullptr);
		Interceptor_.reset ();
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.Poshuku.WebEngineView";
	}

	QString Plugin::GetName () const
	{
		return "Poshuku WebEngineView"_qs;
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Provides QtWebEngine-based backend for Poshuku.");
	}

	QIcon Plugin::GetIcon () const
	{
		return {};
	}

	QSet<QByteArray> Plugin::GetPluginClasses () const
	{
		return { "org.LeechCraft.Poshuku.Plugins/1.0" };
	}

	IWebView_ptr Plugin::CreateWebView ()
	{
		auto view = std::make_shared<CustomWebView> (*Profile_, PoshukuProxy_);
		HandleView (view.get ());
		return view;
	}

	QIcon Plugin::GetIconForUrl (const QUrl& url) const
	{
		return IconDB_->GetIcon (url);
	}

	QIcon Plugin::GetDefaultUrlIcon () const
	{
		return {};
	}

	void Plugin::AddInterceptor (const Interceptor_t& interceptor)
	{
		Interceptor_->Add (interceptor);
	}

	void Plugin::HandleView (CustomWebView *view)
	{
		Interceptor_->RegisterView (view);
		connect (view,
				&QWebEngineView::iconChanged,
				this,
				[this, view] (const QIcon& icon)
				{
					IconDB_->UpdateIcon (view->url (), icon, view->iconUrl ());
				});

		connect (view,
				&CustomWebView::webViewCreated,
				this,
				[this] (const std::shared_ptr<CustomWebView>& view, NewWebViewBehavior::Enum behavior)
				{
					HandleView (view.get ());
					emit webViewCreated (view, behavior);
				});
	}

	void Plugin::initPlugin (QObject *proxyObj)
	{
		PoshukuProxy_ = qobject_cast<IProxyObject*> (proxyObj);
	}
}

LC_EXPORT_PLUGIN (leechcraft_poshuku_webengineview, LC::Poshuku::WebEngineView::Plugin);
