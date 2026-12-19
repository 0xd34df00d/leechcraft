cmake_minimum_required (VERSION 3.10)
project (kinotify)
include (InitLCPlugin NO_POLICY_SCOPE)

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
	INSTALL_SHARE
	HAS_TESTS
	)

AddKinotifyTest (queue SRCS tests/queuetest.cpp kinotify.cpp kinotifywidget.cpp QT_COMPONENTS StateMachine Widgets)
