/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <memory>
#include <QObject>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/azoth/iazothsubplugin.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/azoth/iprotocolplugin.h>

class QTranslator;

namespace LC
{
namespace Azoth
{
class IProxyObject;

namespace Xoox
{
	class GlooxProtocol;
	class VCardStorage;

	class Plugin
		: public QObject
		, public IInfo
		, public IPlugin2
		, public IAzothSubplugin
		, public IHaveSettings
		, public IProtocolPlugin
	{
		Q_OBJECT
		Q_INTERFACES (IInfo
				IPlugin2
				IHaveSettings
				LC::Azoth::IAzothSubplugin
				LC::Azoth::IProtocolPlugin
				)

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.Xoox")

		Util::XmlSettingsDialog_ptr XSD_;

		IProxyObject *PluginProxy_;

		std::shared_ptr<VCardStorage> VCardStorage_;

		std::shared_ptr<GlooxProtocol> GlooxProtocol_;
	public:
		void Init (ICoreProxy_ptr) override;
		void SecondInit () override;
		void Release () override;
		QByteArray GetUniqueID () const override;
		QString GetName () const override;
		QString GetInfo () const override;
		QIcon GetIcon () const override;

		QSet<QByteArray> GetPluginClasses () const override;

		void InitializeWith (IProxyObject&) override;

		Util::XmlSettingsDialog_ptr GetSettingsDialog () const override;

		QObject* GetQObject () override;
		QList<QObject*> GetProtocols () const override;
	signals:
		void gotNewProtocols (const QList<QObject*>&) override;
	};
}
}
}
