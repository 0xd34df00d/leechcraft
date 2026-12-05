/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <QHash>
#include <QPointer>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/azoth/iazothsubplugin.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/core/ihookproxy.h>
#include <interfaces/azoth/iprovidecommands.h>

class QProcess;

namespace LC
{
namespace Azoth
{
class IProxyObject;

namespace SHX
{
	class Plugin
		: public QObject
		, public IInfo
		, public IPlugin2
		, public IAzothSubplugin
		, public IHaveSettings
		, public IProvideCommands
	{
		Q_OBJECT
		Q_INTERFACES (IInfo
				IPlugin2
				IHaveSettings
				LC::Azoth::IAzothSubplugin
				LC::Azoth::IProvideCommands)

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.SHX")

		Util::XmlSettingsDialog_ptr XSD_;
		QHash<QProcess*, QPointer<QObject>> Process2Entry_;

		StaticCommand ExecCommand_;

		IProxyObject *AzothProxy_ = nullptr;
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

		StaticCommands_t GetStaticCommands (ICLEntry*) override;
	private:
		void ExecuteProcess (ICLEntry *entry, const QString& text);
	private slots:
		void handleFinished ();
	};
}
}
}
