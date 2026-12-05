/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QRegularExpression>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/azoth/iazothsubplugin.h>

namespace LC::Azoth::HiLi
{
	class Plugin
		: public QObject
		, public IInfo
		, public IPlugin2
		, public IHaveSettings
		, public IAzothSubplugin
	{
		Q_OBJECT
		Q_INTERFACES (IInfo
				IPlugin2
				IHaveSettings
				LC::Azoth::IAzothSubplugin
			)

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.HiLi")

		Util::XmlSettingsDialog_ptr XmlSettingsDialog_;
		QList<QRegularExpression> RegexpsCache_;
	public:
		void Init (ICoreProxy_ptr) override;
		void SecondInit () override;
		QByteArray GetUniqueID () const override;
		void Release () override;
		QString GetName () const override;
		QString GetInfo () const override;
		QIcon GetIcon () const override;

		QSet<QByteArray> GetPluginClasses () const override;

		Util::XmlSettingsDialog_ptr GetSettingsDialog () const override;

		void InitializeWith (IProxyObject&) override;
	};
}
