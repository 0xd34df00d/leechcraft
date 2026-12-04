/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include <stdexcept>
#include <algorithm>
#include <iostream>
#include <QMessageBox>
#include <QtDebug>
#include <QNetworkProxy>
#include <QAction>
#include <QCryptographicHash>
#include <QAbstractNetworkCache>
#include <QDropEvent>
#include <QInputDialog>
#include <QTimer>
#include <util/xpc/util.h>
#include <util/network/customcookiejar.h>
#include <util/sll/prelude.h>
#include <xmlsettingsdialog/xmlsettingsdialog.h>
#include <interfaces/iinfo.h>
#include <interfaces/ihavetabs.h>
#include <interfaces/iactionsexporter.h>
#include <interfaces/structures.h>
#include <interfaces/entitytesthandleresult.h>
#include <interfaces/ishutdownlistener.h>
#include "components/network/networkaccessmanager.h"
#include "application.h"
#include "pluginmanager.h"
#include "core.h"
#include "xmlsettingsmanager.h"
#include "handlerchoicedialog.h"
#include "tagsmanager.h"
#include "application.h"
#include "newtabmenumanager.h"
#include "tabmanager.h"
#include "localsockethandler.h"
#include "coreinstanceobject.h"
#include "coreplugin2manager.h"
#include "dockmanager.h"
#include "entitymanager.h"
#include "rootwindowsmanager.h"
#include "clargs.h"

using namespace LC::Util;

namespace LC
{
	Core::Core ()
	: NetworkAccessManager_ (new NetworkAccessManager)
	, LocalSocketHandler_ (new LocalSocketHandler)
	, NewTabMenuManager_ (new NewTabMenuManager)
	, CoreInstanceObject_ (new CoreInstanceObject)
	, RootWindowsManager_ (new RootWindowsManager)
	, DM_ (new DockManager (RootWindowsManager_.get (), this))
	{
		CoreInstanceObject_->GetCorePluginManager ()->RegisterHookable (NetworkAccessManager_.get ());
		CoreInstanceObject_->GetCorePluginManager ()->RegisterHookable (DM_);
		CoreInstanceObject_->GetCorePluginManager ()->RegisterHookable (RootWindowsManager_.get ());

		connect (&RootWindowsManager_->GetEmitter (),
				&Util::Emitters::RootWindowsManager::tabIsMoving,
				DM_,
				&DockManager::HandleTabMove);

		connect (CoreInstanceObject_->GetSettingsDialog ().get (),
				SIGNAL (pushButtonClicked (const QString&)),
				this,
				SLOT (handleSettingClicked (const QString&)));

		const auto& plugins = qobject_cast<Application*> (qApp)->GetParsedArguments ().Plugins_;
		PluginManager_ = new PluginManager (plugins, this);
	}

	Core& Core::Instance ()
	{
		static Core core;
		return core;
	}

	namespace
	{
		void CloseModalWidgets ()
		{
			QWidget *prev = nullptr;
			while (const auto modal = QApplication::activeModalWidget ())
			{
				if (modal == prev || !modal->close ())
					break;
				prev = modal;
			}
		}
	}

	void Core::Release (ShutdownReason reason, int exitCode)
	{
		if (RequestedShutdown_)
			return;

		RequestedShutdown_ = reason;

		QTimer::singleShot (0, this,
				[exitCode]
				{
					CloseModalWidgets ();
					qApp->exit (exitCode);
				});
	}

	void Core::PerformRelease ()
	{
		if (!RequestedShutdown_)
			RequestedShutdown_ = ShutdownReason::Quit;

		RootWindowsManager_->Release ();

		// The tabs closed above only `deleteLater ()` themselves, and they have to be gone before their plugins are.
		QCoreApplication::sendPostedEvents (nullptr, QEvent::DeferredDelete);

		LocalSocketHandler_.reset ();
		XmlSettingsManager::Instance ()->setProperty ("FirstStart", "false");

		PluginManager_->Release (*RequestedShutdown_);
		delete PluginManager_;

		CoreInstanceObject_.reset ();

		NetworkAccessManager_.reset ();

		XmlSettingsManager::Instance ()->Release ();
	}

	bool Core::IsShuttingDown () const
	{
		return RequestedShutdown_.has_value ();
	}

	DockManager* Core::GetDockManager () const
	{
		return DM_;
	}

	IShortcutProxy* Core::GetShortcutProxy () const
	{
		return CoreInstanceObject_->GetShortcutProxy ();
	}

	QList<QList<QAction*>> Core::GetActions2Embed () const
	{
		const auto& plugins = PluginManager_->GetAllCastableTo<IActionsExporter*> ();

		auto result = Util::Map (plugins,
				[] (const IActionsExporter *plugin)
					{ return plugin->GetActions (ActionsEmbedPlace::CommonContextMenu); });
		result.removeAll ({});
		return result;
	}

	QAbstractItemModel* Core::GetPluginsModel () const
	{
		return PluginManager_;
	}

	PluginManager* Core::GetPluginManager () const
	{
		return PluginManager_;
	}

	CoreInstanceObject* Core::GetCoreInstanceObject () const
	{
		return CoreInstanceObject_.get ();
	}

	void Core::PostSecondInit (QObject *plugin)
	{
		if (qobject_cast<IHaveTabs*> (plugin))
			GetNewTabMenuManager ()->AddObject (plugin);
	}

	void Core::DelayedInit ()
	{
		const auto& args = qobject_cast<Application*> (qApp)->GetParsedArguments ();
		if (args.ListPluginsRequested_)
		{
			for (auto loader : PluginManager_->GetAllAvailable ())
				std::cout << "Found plugin: " << loader->GetFileName ().toUtf8 ().constData () << std::endl;
			std::exit (0);
		}

		PluginManager_->Init (args.SafeMode_);

		NewTabMenuManager_->SetToolbarActions (GetActions2Embed ());

		using namespace std::chrono_literals;
		QTimer::singleShot (10s,
				this,
				[this]
				{
					EntityManager em { nullptr, nullptr };
					for (const auto& error : PluginManager_->GetPluginLoadErrors ())
						em.HandleEntity (Util::MakeNotification (tr ("Plugin load error"),
								error, Priority::Critical));
				});

		emit initialized ();
	}

	QNetworkAccessManager* Core::GetNetworkAccessManager () const
	{
		return NetworkAccessManager_.get ();
	}

	RootWindowsManager* Core::GetRootWindowsManager () const
	{
		return RootWindowsManager_.get ();
	}

	NewTabMenuManager* Core::GetNewTabMenuManager () const
	{
		return NewTabMenuManager_.get ();
	}

	void Core::handleSettingClicked (const QString& name)
	{
		auto win = RootWindowsManager_->GetPreferredWindow ();
		if (name == "ClearCache")
		{
			if (QMessageBox::question (win,
						"LeechCraft",
						tr ("Do you really want to clear the network cache?"),
						QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
				return;

			QAbstractNetworkCache *cache = NetworkAccessManager_->cache ();
			if (cache)
				cache->clear ();
		}
		else if (name == "ClearCookies")
		{
			if (QMessageBox::question (win,
						"LeechCraft",
						tr ("Do you really want to clear cookies?"),
						QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
				return;

			const auto jar = static_cast<CustomCookieJar*> (NetworkAccessManager_->cookieJar ());
			jar->setAllCookies ({});
		}
		else if (name == "SetStartupPassword")
		{
			if (QMessageBox::question (win,
						"LeechCraft",
						tr ("This security measure is easily circumvented by modifying "
							"LeechCraft's settings files (or registry on Windows) in a text "
							"editor. For proper and robust protection consider using some "
							"third-party tools like <em>encfs</em> (http://www.arg0.net/encfs/)."
							"<br/><br/>Accept this dialog if you understand the above and "
							"this kind of security through obscurity is OK for you."),
						QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok)
				return;

			bool ok = false;
			const auto& newPass = QInputDialog::getText (win,
					"LeechCraft",
					tr ("Enter new startup password:"),
					QLineEdit::Password,
					QString (),
					&ok);
			if (!ok)
				return;

			QString contents;
			if (!newPass.isEmpty ())
				contents = QString::fromLatin1 (QCryptographicHash::hash (newPass.toUtf8 (),
						QCryptographicHash::Sha1).toHex ());
			XmlSettingsManager::Instance ()->setProperty ("StartupPassword", contents);
		}
	}
}
