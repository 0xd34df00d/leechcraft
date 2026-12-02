/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "torrentmaker.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProgressDialog>
#include <QMessageBox>
#include <QDir>
#include <QtDebug>
#include <QMainWindow>
#include <libtorrent/create_torrent.hpp>
#include <libtorrent/version.hpp>
#include <util/xpc/util.h>
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/irootwindowsmanager.h>
#include <interfaces/core/ientitymanager.h>
#include "newtorrentparams.h"

namespace LC::BitTorrent
{
	namespace
	{
		bool FileFilter (const std::string& pathStr)
		{
			QFileInfo fi { QString::fromStdString (pathStr) };
			return fi.isReadable () && !fi.isHidden () &&
					(fi.isDir () || fi.isFile () || fi.isSymLink ());
		}

		void ReportError (const Util::RichTextString& error)
		{
			const auto& entity = Util::MakeNotification ("BitTorrent", error, Priority::Critical);
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (entity);
		}

		struct Tr
		{
			// for compatibility with earlier translation files
			Q_DECLARE_TR_FUNCTIONS (LC::BitTorrent::TorrentMaker)
		};
	}

	std::optional<QString> CreateTorrent (const NewTorrentParams& params)
	{
		QString filename = params.Output_;
		if (!filename.endsWith (".torrent"))
			filename.append (".torrent");
		QFile file (filename);
		if (!file.open (QIODevice::WriteOnly | QIODevice::Truncate))
		{
			ReportError (Util::PlainTextString { Tr::tr ("Could not open file %1 for write!") }.Arg (Util::Name (filename)));
			return {};
		}

		const auto& fullPath = params.Path_.toStdString ();
		QByteArray outbuf;
		try
		{
#if LIBTORRENT_VERSION_NUM >= 20100
			libtorrent::create_torrent ct { libtorrent::list_files (fullPath, FileFilter), params.PieceSize_ };
#else
			libtorrent::file_storage fs;
			libtorrent::add_files (fs, fullPath, FileFilter);
			libtorrent::create_torrent ct (fs, params.PieceSize_);
#endif

			ct.set_creator (qPrintable (QString ("LeechCraft BitTorrent %1")
						.arg (GetProxyHolder ()->GetVersion ())));
			if (!params.Comment_.isEmpty ())
				ct.set_comment (params.Comment_.toUtf8 ().constData ());
			for (const auto& seed : params.URLSeeds_)
				ct.add_url_seed (seed.toStdString ());
			ct.set_priv (!params.DHTEnabled_);

			if (params.DHTEnabled_)
				for (int i = 0; i < params.DHTNodes_.size (); ++i)
				{
					QStringList splitted = params.DHTNodes_.at (i).split (":");
					ct.add_node (std::pair<std::string, int> (splitted [0].trimmed ().toStdString (),
								splitted [1].trimmed ().toInt ()));
				}

			ct.add_tracker (params.AnnounceURL_.toStdString ());

			QProgressDialog pd;
			pd.setWindowTitle (Tr::tr ("Hashing torrent..."));
			pd.setMaximum (ct.num_pieces ());
			libtorrent::set_piece_hashes (ct,
					fullPath,
					[&pd] (libtorrent::piece_index_t i) { pd.setValue (static_cast<int> (i)); });

			libtorrent::bencode (std::back_inserter (outbuf), ct.generate ());
		}
		catch (const libtorrent::system_error& e)
		{
			qWarning () << "torrent creation failed:" << e.what () << e.code ().category ().name ();
			ReportError (Util::PlainTextString { Tr::tr ("Torrent creation failed: %1").arg (QString::fromUtf8 (e.what ())) });
			return {};
		}
		file.write (outbuf);
		file.close ();

		auto rootWM = GetProxyHolder ()->GetRootWindowsManager ();
		if (QMessageBox::question (rootWM->GetPreferredWindow (),
					"LeechCraft",
					Tr::tr ("Torrent file generated: %1.<br />Do you want to start seeding now?")
						.arg (QDir::toNativeSeparators (filename)),
					QMessageBox::Yes | QMessageBox::No) ==
				QMessageBox::Yes)
			return { filename };

		return {};
	}

}
