/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QObject>
#include <util/sll/trackingpointer.h>
#include <util/threads/coro/corocontext.h>
#include <util/threads/coro/taskfwd.h>
#include <interfaces/iinfo.h>
#include <interfaces/iplugin2.h>
#include <interfaces/azoth/iazothsubplugin.h>
#include <interfaces/ihavesettings.h>
#include <interfaces/azoth/iprovidecommands.h>

namespace Media
{
	struct AudioInfo;
	class ICurrentSongKeeper;
}

namespace LC::Azoth
{
class IProxyObject;

namespace Xtazy
{
	class TuneSourceBase;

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

		LC_PLUGIN_METADATA ("org.LeechCraft.Azoth.Xtazy")

		IProxyObject *AzothProxy_ = nullptr;
		ICoreProxy_ptr Proxy_;

		Media::ICurrentSongKeeper *Keeper_ = nullptr;

		Util::XmlSettingsDialog_ptr XSD_;

		using UploadNotifee_t = std::pair<QPointer<QObject>, QString>;
		QMap<QString, QList<UploadNotifee_t>> PendingUploads_;

		StaticCommands_t Commands_;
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
		bool SendCurrentSong (ICLEntry*, QString&);
		bool HandleShare (ICLEntry*, QString&);
		Util::ContextTask<void> UploadTrack (Util::TrackingPointer<ICLEntry>, QString localPath);

		void SendAudioInfo (const Media::AudioInfo&);
	private slots:
		void publish (const Media::AudioInfo&);
		void handleFileUploaded (const QString&, const QUrl&);

		void handleAutoPublishChanged ();

	LC_CORO_CONTEXT
	};
}
}
