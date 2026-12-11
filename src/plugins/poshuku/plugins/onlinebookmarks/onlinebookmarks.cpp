/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2011  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "onlinebookmarks.h"
#include <QIcon>
#include <QMenu>
#include <QStandardItemModel>
#include <QMessageBox>
#include <xmlsettingsdialog/xmlsettingsdialog.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/iiconthememanager.h>
#include "xmlsettingsmanager.h"
#include "core.h"
#include "accountssettings.h"

namespace LC
{
namespace Poshuku
{
namespace OnlineBookmarks
{
	void Plugin::Init (ICoreProxy_ptr proxy)
	{
		SettingsDialog_.reset (new Util::XmlSettingsDialog);
		SettingsDialog_->RegisterObject (&XmlSettingsManager::Instance (),
				"poshukuonlinebookmarkssettings.xml");

		auto& core = Core::Instance ();
		core.SetProxy (proxy);

		SyncMenu_ = std::make_unique<QMenu> (tr ("Sync bookmarks"));
		SyncMenu_->addAction (tr ("Sync"), &core, &Core::syncBookmarks)->setProperty ("ActionIcon", "folder-sync");
		SyncMenu_->addAction (tr ("Upload only"), &core, &Core::uploadBookmarks)->setProperty ("ActionIcon", "svn-commit");
		SyncMenu_->addAction (tr ("Download only"), &core, &Core::downloadBookmarks)->setProperty ("ActionIcon", "svn-update");
		SyncMenu_->addAction (tr ("Download all"), &core, &Core::downloadAllBookmarks)->setProperty ("ActionIcon", "download");
		proxy->GetIconThemeManager ()->UpdateIconset (SyncMenu_->actions ());
	}

	void Plugin::SecondInit ()
	{
		SettingsDialog_->SetCustomWidget ("Accounts",
				Core::Instance ().GetAccountsSettingsWidget ());
		Core::Instance ().GetAccountsSettingsWidget ()->InitServices ();

		if (XmlSettingsManager::Instance ().Property ("DownloadGroup", false).toBool ())
			Core::Instance ().checkDownloadPeriod ();

		if (XmlSettingsManager::Instance ().Property ("UploadGroup", false).toBool ())
			Core::Instance ().checkUploadPeriod ();
	}

	void Plugin::Release ()
	{
	}

	QByteArray Plugin::GetUniqueID () const
	{
		return "org.LeechCraft.Poshuku.OnlineBookmarks";
	}

	QString Plugin::GetName () const
	{
		return "Poshuku OnlineBookmarks";
	}

	QString Plugin::GetInfo () const
	{
		return tr ("Sync local bookmarks with your account in online bookmark services like Read It Later.");
	}

	QIcon Plugin::GetIcon () const
	{
		return GetProxyHolder ()->GetIconThemeManager ()->GetPluginIcon ();
	}

	QSet<QByteArray> Plugin::GetPluginClasses () const
	{
		QSet<QByteArray> result;
		result << "org.LeechCraft.Poshuku.Plugins/1.0";
		return result;
	}

	Util::XmlSettingsDialog_ptr Plugin::GetSettingsDialog () const
	{
		return SettingsDialog_;
	}

	QSet<QByteArray> Plugin::GetExpectedPluginClasses () const
	{
		return Core::Instance ().GetExpectedPluginClasses ();
	}

	void Plugin::AddPlugin (QObject *plugin)
	{
		Core::Instance ().AddPlugin (plugin);
	}

	void Plugin::initPlugin (QObject *proxy)
	{
		Core::Instance ().SetPluginProxy (proxy);
	}

	void Plugin::hookTabBarContextMenuActions (IHookProxy_ptr proxy, const QObject*) const
	{
		auto actions = proxy->GetValue ("endActions").value<QObjectList> ();
		actions << SyncMenu_->menuAction ();
		proxy->SetValue ("endActions", QVariant::fromValue (actions));
	}

}
}
}

LC_EXPORT_PLUGIN (leechcraft_poshuku_onlinebookmarks,
		LC::Poshuku::OnlineBookmarks::Plugin);
