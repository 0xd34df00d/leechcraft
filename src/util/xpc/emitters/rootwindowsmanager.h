/**********************************************************************
 * LeechCraft - modular cross-platform feature rich internet client.
 * Copyright (C) 2006-2014  Georg Rudoy
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE or copy at https://www.boost.org/LICENSE_1_0.txt)
 **********************************************************************/

#pragma once

#include <optional>
#include <QObject>
#include "../xpcconfig.h"

class QWidget;

namespace LC::Util::Emitters
{
	/** @brief The signals of an `IRootWindowsManager`.
	 *
	 * @sa IRootWindowsManager::GetEmitter()
	 */
	class UTIL_XPC_API RootWindowsManager final : public QObject
	{
		Q_OBJECT
	public:
		using QObject::QObject;

		/** @brief A change of the current window.
		 *
		 * `FromWindowIndex_` is empty if there has been no current window
		 * or it has been removed since.
		 *
		 * @sa currentWindowChanged()
		 */
		struct CurrentWindowChange
		{
			std::optional<int> FromWindowIndex_;
			int ToWindowIndex_;
		};

		/** @brief A tab moving from one window to another.
		 *
		 * @sa tabIsMoving(), tabMoved()
		 */
		struct TabMove
		{
			int FromWindowIndex_;
			int ToWindowIndex_;
			QWidget *Tab_;
		};
	Q_SIGNALS:
		/** @brief Emitted after a new window is added.
		 *
		 * @param index The index of the new window.
		 *
		 * @sa windowRemoved()
		 */
		void windowAdded (int index);

		/** @brief Emitted before the window at `index` is removed.
		 *
		 * The window and its helpers are still available by `index` via
		 * `IRootWindowsManager::GetMainWindow()`, `GetMWProxy()` and
		 * `GetTabWidget()`.
		 *
		 * @param index The index of the window being removed.
		 *
		 * @sa windowAdded()
		 */
		void windowRemoved (int index);

		/** @brief Emitted when another LeechCraft window becomes the current one.
		 *
		 * The current window is the main window that got the focus last,
		 * so dialogs and other windows don't change it.
		 *
		 * @param change The previous and the new current windows.
		 */
		void currentWindowChanged (const CurrentWindowChange& change);

		/** @brief Emitted after `tab` is added to the window `windowIdx`.
		 *
		 * @param windowIdx The index of the window the tab is added to.
		 * @param tab The added tab.
		 *
		 * @sa tabIsRemoving()
		 */
		void tabAdded (int windowIdx, QWidget *tab);

		/** @brief Emitted before `tab` is removed from the window `windowIdx`.
		 *
		 * @param windowIdx The index of the window the tab is removed from.
		 * @param tab The tab being removed.
		 *
		 * @sa tabAdded()
		 */
		void tabIsRemoving (int windowIdx, QWidget *tab);

		/** @brief Emitted before a tab is moved to another window.
		 *
		 * @param move The tab and the windows it moves between.
		 *
		 * @sa tabMoved()
		 */
		void tabIsMoving (const TabMove& move);

		/** @brief Emitted after a tab is moved to another window.
		 *
		 * @param move The tab and the windows it has moved between.
		 *
		 * @sa tabIsMoving()
		 */
		void tabMoved (const TabMove& move);

		/** @brief Emitted after `tab` is moved inside the window `windowIdx`.
		 *
		 * This covers the moves made through `ICoreTabWidget::MoveTab()`, but
		 * not the tabs dragged by the user.
		 *
		 * @param windowIdx The index of the window the tab is in.
		 * @param tab The moved tab.
		 *
		 * @sa tabMoved()
		 */
		void tabReordered (int windowIdx, QWidget *tab);
	};
}
