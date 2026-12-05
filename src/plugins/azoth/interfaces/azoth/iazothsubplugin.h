/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <QtPlugin>

namespace LC::Azoth
{
	class IProxyObject;

	class IAzothSubplugin
	{
	protected:
		virtual ~IAzothSubplugin () = default;
	public:
		virtual void InitializeWith (IProxyObject&) = 0;
	};
}

Q_DECLARE_INTERFACE (LC::Azoth::IAzothSubplugin, "org.Deviant.LeechCraft.Azoth.IAzothSubplugin/1.0")
