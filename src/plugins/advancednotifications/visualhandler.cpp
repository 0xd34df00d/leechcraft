/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#include "visualhandler.h"
#include <interfaces/core/icoreproxy.h>
#include <interfaces/core/ientitymanager.h>
#include <util/xpc/util.h>
#include <util/xpc/entityconstants.h>
#include <util/xpc/an/constants.h>
#include <util/xpc/an/entityfields.h>
#include <util/sll/qtutil.h>

namespace LC::AdvancedNotifications
{
	NotificationMethod VisualHandler::GetHandlerMethod () const
	{
		return NMVisual;
	}

	namespace
	{
		QString GetNotificationId (const Entity& event)
		{
			const auto& senderId = event.Additional_ [AN::EF::SenderID].toString ();
			const auto& eventId = event.Additional_ [AN::EF::EventID].toString ();
			return senderId + '/' + eventId;
		}
	}

	void VisualHandler::Handle (const Entity& orig, const QList<const NotificationRule*>&)
	{
		if (orig.Additional_ [AN::EF::EventCategory].toString () == AN::CatEventCancel)
		{
			const auto& close = Util::MakeNotificationClose (GetNotificationId (orig));
			GetProxyHolder ()->GetEntityManager ()->HandleEntity (close);
			return;
		}

		Entity e = orig;

		if (Util::GetNotificationText (e).IsEmpty ())
		{
			qWarning () << Q_FUNC_INFO
					<< "refusing to rehandle entity with empty text:"
					<< e.Entity_
					<< e.Additional_;
			return;
		}

		for (auto i = e.Additional_.begin (); i !=  e.Additional_.end (); )
		{
			const auto& key = i.key ();
			if (key.startsWith ("org.LC.AdvNotifications."_ql))
				i = e.Additional_.erase (i);
			else
				++i;
		}

		static const auto advSuffix = "+advanced"_ql;
		if (e.Mime_.endsWith (advSuffix))
			e.Mime_.remove (advSuffix);

		e.Additional_ [EF::NotificationId] = GetNotificationId (orig);

		GetProxyHolder ()->GetEntityManager ()->HandleEntity (e);
	}
}
