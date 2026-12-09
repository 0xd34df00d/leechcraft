cmake_minimum_required (VERSION 3.10)
project (otlozhu)
include (InitLCPlugin NO_POLICY_SCOPE)

LC_DEFINE_PLUGIN (
	SRCS
		otlozhu.cpp
		todotab.cpp
		core.cpp
		todomanager.cpp
		todoitem.cpp
		todostorage.cpp
		storagemodel.cpp
		addtododialog.cpp
		todolistdelegate.cpp
		todosfproxymodel.cpp
		notificationsmanager.cpp
		icalgenerator.cpp
		icalparser.cpp
		itemsmergedialog.cpp
		editcommentdialog.cpp
		editdatedialog.cpp
	SETTINGS otlozhusettings.xml
	QT_COMPONENTS Widgets Xml
	INSTALL_SHARE
	)
