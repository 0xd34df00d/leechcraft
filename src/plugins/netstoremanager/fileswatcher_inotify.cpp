/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2010-2012  Oleg Linkin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "fileswatcher_inotify.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <sys/inotify.h>
#include <sys/poll.h>
#include <QFile>
#include <QtDebug>
#include <QStringList>
#include <QTimer>
#include <QRegularExpression>
#include "utils.h"

namespace LC
{
namespace NetStoreManager
{
	namespace
	{
		bool IsInSubtree (const QString& path, const QString& root)
		{
			return path == root || path.startsWith (root + u'/');
		}
	}

	FilesWatcherInotify::FilesWatcherInotify (QObject *parent)
	: FilesWatcherBase (parent)
	, INotifyDescriptor_ (inotify_init ())
	, WatchMask_ (IN_CREATE | IN_DELETE | IN_DELETE_SELF | IN_MODIFY |IN_MOVED_FROM | IN_MOVED_TO)
	, WaitMSecs_ (50)
	, Timer_ (new QTimer (this))
	{
		if (INotifyDescriptor_ < 0)
			throw std::runtime_error ("inotify_init failed. Synchronization will not work.");

		EventSize_ = sizeof (struct inotify_event);
		BufferLength_ = 1024 * (EventSize_ + 16);

		connect (Timer_,
				SIGNAL (timeout ()),
				this,
				SLOT (checkNotifications ()));
	}

	void FilesWatcherInotify::AddPath (const QString& path)
	{
		const int fd = inotify_add_watch (INotifyDescriptor_, path.toUtf8 ().constData (), WatchMask_);
		if (fd < 0)
		{
			const auto error = errno;
			qWarning () << Q_FUNC_INFO
					<< "unable to watch"
					<< path
					<< std::strerror (error);
			return;
		}

		WatchedPathes2Descriptors_.insert ({ path, fd });

		if (!Timer_->isActive ())
			Timer_->start (1000);
	}

	void FilesWatcherInotify::MoveWatchedSubtree (const QString& from, const QString& to)
	{
		RemoveWatchedSubtree (to);

		QStringList moved;
		for (const auto& pair : WatchedPathes2Descriptors_.left)
			if (IsInSubtree (pair.first, from))
				moved << pair.first;

		auto& paths = WatchedPathes2Descriptors_.left;
		for (const auto& path : moved)
			paths.replace_key (paths.find (path), to + path.mid (from.size ()));
	}

	void FilesWatcherInotify::RemoveWatchedSubtree (const QString& root)
	{
		auto& paths = WatchedPathes2Descriptors_.left;
		for (auto it = paths.begin (); it != paths.end (); )
			if (IsInSubtree (it->first, root))
			{
				inotify_rm_watch (INotifyDescriptor_, it->second);
				it = paths.erase (it);
			}
			else
				++it;
	}

	void FilesWatcherInotify::HandleNotification (int descriptor)
	{
		const auto buffer = std::make_unique<char []> (BufferLength_);
		ssize_t length = read (descriptor, buffer.get (), BufferLength_);
		if (length < 0)
		{
			qDebug () << "read error";
			return;
		}

		const auto findPath = [this] (int descriptor) -> std::optional<QString>
		{
			const auto pos = WatchedPathes2Descriptors_.right.find (descriptor);
			if (pos == WatchedPathes2Descriptors_.right.end ())
				return {};
			return pos->second;
		};

		int i = 0;

		QList<inotify_event*> eventsBuffer;
		while (i < length)
		{
			struct inotify_event *event = reinterpret_cast<inotify_event*> (&buffer [i]);
			i += EventSize_ + event->len;

			const auto watchedPath = findPath (event->wd);
			if (!watchedPath)
				continue;

			const auto& path = *watchedPath;
			const QString fullPath = path + "/" + QFile::decodeName (event->name);

// 			if (!(event->mask & IN_ISDIR) &&
// 					IsInExceptionList (fullPath))
// 				continue;

			if (event->mask & IN_CREATE)
			{
				if (event->mask & IN_ISDIR)
					AddPathWithNotify (fullPath);
				else
					emit fileWasCreated (fullPath);
			}
			else if (event->mask & IN_DELETE)
			{
				if (!(event->mask & IN_ISDIR))
					emit fileWasRemoved (fullPath);
			}
			else if (event->mask & IN_MODIFY)
			{
				if (!(event->mask & IN_ISDIR))
					emit fileWasUpdated (fullPath);
			}
			else if (event->mask & IN_MOVED_FROM)
			{
				eventsBuffer << event;
			}
			else if (event->mask & IN_MOVED_TO)
			{
				const auto movedFrom = std::ranges::find (eventsBuffer, event->cookie, &inotify_event::cookie);
				if (movedFrom == eventsBuffer.end ())
				{
					if (event->mask & IN_ISDIR)
						AddPathWithNotify (fullPath);
					else
						emit fileWasCreated (fullPath);
				}
				else if ((*movedFrom)->wd == event->wd)
				{
					const QString oldPath = path + "/" + QFile::decodeName ((*movedFrom)->name);
					if (event->mask & IN_ISDIR)
						MoveWatchedSubtree (oldPath, fullPath);

					emit entryWasRenamed (oldPath, fullPath);
					eventsBuffer.erase (movedFrom);
				}
				else
				{
					if (const auto oldPrePath = findPath ((*movedFrom)->wd))
					{
						const QString oldPath = *oldPrePath + "/" + QFile::decodeName ((*movedFrom)->name);
						if (event->mask & IN_ISDIR)
							MoveWatchedSubtree (oldPath, fullPath);
						emit entryWasMoved (oldPath, fullPath);
					}
					eventsBuffer.erase (movedFrom);
				}
			}
			else if (event->mask & IN_DELETE_SELF)
				emit dirWasRemoved (path);

			if (event->mask & IN_IGNORED)
				RemoveWatchingPath (event->wd);
		}

		for (auto it = eventsBuffer.begin (); it < eventsBuffer.end (); )
		{
			if (const auto path = findPath ((*it)->wd))
			{
				const QString fullPath = *path + "/" + QFile::decodeName ((*it)->name);

				if ((*it)->mask & IN_ISDIR)
				{
					RemoveWatchedSubtree (fullPath);
					emit dirWasRemoved (fullPath);
				}
				else
					emit fileWasRemoved (fullPath);
			}

			it = eventsBuffer.erase (it);
		}
	}

	void FilesWatcherInotify::AddPathWithNotify (const QString& path)
	{
		if (!QFileInfo (path).isDir ())
			return;

		AddPath (path);
		emit dirWasCreated (path);
		const auto paths = Utils::ScanDir (QDir::AllEntries | QDir::NoDotAndDotDot,
				path,
				true);
		for (const auto& p : paths)
			if (QFileInfo (p).isDir ())
			{
				AddPath (p);
				emit dirWasCreated (p);
			}
			else
				emit fileWasCreated (p);
	}

	bool FilesWatcherInotify::IsInExceptionList (const QString& path) const
	{
		if (ExceptionMasks_.isEmpty ())
			return false;

		for (const auto& mask : ExceptionMasks_)
		{
			auto rx = QRegularExpression::fromWildcard (mask, Qt::CaseInsensitive);
			if (rx.match (path).hasMatch ())
			{
				qDebug () << "entry with name"
						<< QFileInfo (path).fileName ()
						<< "was ignored by "
						<< mask;
				return true;
			}
		}

		return false;
	}

	void FilesWatcherInotify::RemoveWatchingPath (int descriptor)
	{
		inotify_rm_watch (INotifyDescriptor_, descriptor);
		WatchedPathes2Descriptors_.right.erase (descriptor);
	}

	void FilesWatcherInotify::updatePaths (const QStringList& paths)
	{
		for (const auto& path : paths)
			if (!WatchedPathes2Descriptors_.left.count (path))
				AddPath (path);

		const auto isSynced = [&paths] (const QString& path)
		{
			return std::ranges::any_of (paths,
					[&path] (const QString& root) { return IsInSubtree (path, root); });
		};

		for (auto it = WatchedPathes2Descriptors_.left.begin ();
				it != WatchedPathes2Descriptors_.left.end (); )
		{
			if (isSynced (it->first))
				++it;
			else
			{
				inotify_rm_watch (INotifyDescriptor_, it->second);
				it = WatchedPathes2Descriptors_.left.erase (it);
			}
		}
	}

	void FilesWatcherInotify::checkNotifications ()
	{
		struct pollfd pfd = { INotifyDescriptor_, POLLIN, 0 };
		int res = poll (&pfd, 1, WaitMSecs_);

		if (res < 0)
			qDebug () << "error";
		else if (!res)
		{
		}
		else
			HandleNotification (INotifyDescriptor_);
	}

	void FilesWatcherInotify::release ()
	{
		for (auto map : WatchedPathes2Descriptors_.left)
			inotify_rm_watch (INotifyDescriptor_, map.second);

		WatchedPathes2Descriptors_.clear ();
		close (INotifyDescriptor_);
	}

	void FilesWatcherInotify::updateExceptions (QStringList masks)
	{
		ExceptionMasks_ = masks;
		ExceptionMasks_.removeAll ("");
		ExceptionMasks_.removeDuplicates ();

		for (const auto& pair : WatchedPathes2Descriptors_.left)
			if (IsInExceptionList (pair.first))
				RemoveWatchingPath (pair.second);
	}
}
}
