add_util_library (util-xpc
	SRCS
		basehookinterconnector.cpp
		defaulthookproxy.cpp
		notificationactionhandler.cpp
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
