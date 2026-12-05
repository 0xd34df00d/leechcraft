/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/azoth/iazothsubplugin.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/core/ihookproxy.h>

namespace LC::Azoth
{
class ICLEntry;
class IProxyObject;

namespace Autopaste
{
	class ActionsStorage;

	class Plugin
		: public QObject
		, public IInfo
		, public IPlugin2
		, public IAzothSubplugin
		, public IHaveSettings
	{
		Q_OBJECT
		Q_INTERFACES (IInfo
				IPlugin2
				IHaveSettings
				LC::Azoth::IAzothSubplugin
				)

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.Autopaste")

		IProxyObject *AzothProxy_ = nullptr;

		Util::XmlSettingsDialog_ptr XmlSettingsDialog_;

		ActionsStorage *ActionsStorage_ = nullptr;
	public:
		void Init (ICoreProxy_ptr) override;
		void SecondInit () override;
		QByteArray GetUniqueID () const override;
		void Release () override;
		QString GetName () const override;
		QString GetInfo () const override;
		QIcon GetIcon () const override;

		QSet<QByteArray> GetPluginClasses () const override;

		void InitializeWith (IProxyObject&) override;

		Util::XmlSettingsDialog_ptr GetSettingsDialog () const override;
	public slots:
		void hookEntryActionAreasRequested (LC::IHookProxy_ptr proxy,
				QObject *action,
				QObject *entry);
		void hookEntryActionsRequested (LC::IHookProxy_ptr proxy,
				QObject *entry);
	private slots:
		void handlePasteRequested (QObject*);
	};
}
}
