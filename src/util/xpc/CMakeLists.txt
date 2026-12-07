add_util_library (util-xpc
	SRCS
		basehookinterconnector.cpp
		defaulthookproxy.cpp
		notificationactionhandler.cpp
		notificationclose.cpp
		passutils.cpp
		stdanfields.cpp
		stddatafiltermenucreator.cpp
		util.cpp
		anutil.cpp
		introspectable.cpp
		screensaverprohibitor.cpp
		an/constants.cpp
		an/entityfields.cpp
		entityconstants.cpp
		downloaderrorstrings.cpp
		progressmanager.cpp
		sessionprops.cpp
		emitters/rootwindowsmanager.cpp
	DEPENDS
		leechcraft-util-models
		leechcraft-util-sll
		leechcraft-util-sys
	USES Widgets
	)

if (ENABLE_UTIL_TESTS)
	include_directories (${CMAKE_CURRENT_BINARY_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR})
	AddUtilTest (xpc_notificationclose tests/notificationclosetest.cpp UtilXpcNotificationCloseTest leechcraft-util-xpc)
endif ()
