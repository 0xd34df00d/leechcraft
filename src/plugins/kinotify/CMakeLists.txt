cmake_minimum_required (VERSION 3.10)
project (kinotify)
include (InitLCPlugin NO_POLICY_SCOPE)

if (WITH_X11)
	find_package (PkgConfig)
	pkg_check_modules (X11 REQUIRED IMPORTED_TARGET x11)
endif ()

LC_DEFINE_PLUGIN (
	SRCS
		kinotify.cpp
		kinotifywidget.cpp
		$<$<BOOL:${WITH_X11}>:fswinwatcher_x11.cpp>
		$<$<PLATFORM_ID:Windows>:fswinwatcher_win.cpp>
		$<$<PLATFORM_ID:Darwin>:fswinwatcher_mac.mm>
		$<$<NOT:$<OR:$<BOOL:${WITH_X11}>,$<PLATFORM_ID:Windows,Darwin>>>:fswinwatcher.cpp>
	SETTINGS kinotifysettings.xml
	QT_COMPONENTS StateMachine Widgets
	LINK_LIBRARIES
		$<$<BOOL:${WITH_X11}>:PkgConfig::X11>
		"$<$<PLATFORM_ID:Darwin>:-framework AppKit>"
		"$<$<PLATFORM_ID:Darwin>:-framework CoreGraphics>"
		"$<$<PLATFORM_ID:Darwin>:-framework CoreFoundation>"
	INSTALL_SHARE
	HAS_TESTS
	)

AddKinotifyTest (queue SRCS tests/queuetest.cpp kinotify.cpp kinotifywidget.cpp QT_COMPONENTS StateMachine Widgets)
