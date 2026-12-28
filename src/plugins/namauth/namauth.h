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
#include <util/threads/coro/taskfwd.h>
#include <util/threads/coro/corocontext.h>
#include <interfaces/iinfo.h>
#include "namhandler.h"

namespace LC::NamAuth
{
	class Plugin : public QObject
				 , public IInfo
	{
		Q_OBJECT
		Q_INTERFACES (IInfo)

		LC_PLUGIN_METADATA ("org.LeechCraft.NamAuth")

		std::unique_ptr<NamHandler> Handler_;
	public:
		void Init (ICoreProxy_ptr) override;
		void SecondInit () override;
		QByteArray GetUniqueID () const override;
		void Release () override;
		QString GetName () const override;
		QString GetInfo () const override;
		QIcon GetIcon () const override;
	private:
		Util::ContextTask<> StartChecks ();
		void InitStorage (const ICoreProxy_ptr&);

		LC_CORO_CONTEXT
	};
}
