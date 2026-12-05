/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#ifndef PLUGINS_AZOTH_PLUGINS_ISTERIQUE_ISTERIQUE_H
#define PLUGINS_AZOTH_PLUGINS_ISTERIQUE_ISTERIQUE_H
#include <QObject>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/azoth/iazothsubplugin.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/core/ihookproxy.h>

namespace LC::Azoth
{
	class IMessage;
}

namespace LC
{
namespace Azoth
{
namespace Isterique
{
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

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.Isterique")

		Util::XmlSettingsDialog_ptr SettingsDialog_;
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
	private:
		void Decapsify (IMessage& msg);
	};
}
}
}

#endif
