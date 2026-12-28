cmake_minimum_required (VERSION 3.10)
project (azoth)
include (InitLCPlugin NO_POLICY_SCOPE)

option (ENABLE_MEDIACALLS "Enable support for media calls" ON)

option (WITH_DOCS "Enable building documentation (requires Doxygen)" OFF)
if (WITH_DOCS)
	find_package (Doxygen REQUIRED)

	set (DOXYDIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../doc/doxygen/azoth/")
	set (DOXYFILE "${DOXYDIR}/Doxyfile")

	add_custom_target (doc_azoth ALL
		"sed" "-i" "s/^PROJECT_NUMBER.*/PROJECT_NUMBER = '${LEECHCRAFT_VERSION}'/" "${DOXYFILE}"
		COMMAND "${DOXYGEN_EXECUTABLE}" "${DOXYFILE}"
		COMMAND "mv" "-f" "${DOXYDIR}/out" "${CMAKE_CURRENT_BINARY_DIR}/out"
		WORKING_DIRECTORY "${DOXYDIR}"
	)
endif ()

if (ENABLE_MEDIACALLS)
	add_definitions (-DENABLE_MEDIACALLS)
	set (EXTRA_MULTIMEDIA_LIBRARY Multimedia)
endif ()

add_util_library (azoth-util
	SRCS
		util/azoth/emitters/core/entriesmanager.cpp
		util/azoth/emitters/account.cpp
		util/azoth/emitters/attention.cpp
		util/azoth/emitters/clentry.cpp
		util/azoth/emitters/contactactivity.cpp
		util/azoth/emitters/contactlocation.cpp
		util/azoth/emitters/contactmood.cpp
		util/azoth/emitters/contacttune.cpp
		util/azoth/emitters/mediacall.cpp
		util/azoth/emitters/mucentry.cpp
		util/azoth/emitters/mucperms.cpp
		util/azoth/emitters/protocol.cpp
		util/azoth/emitters/transfermanager.cpp
		util/azoth/anconstants.cpp
		util/azoth/entryidops.cpp
		util/azoth/hooks.cpp
		util/azoth/util.cpp
	USES Widgets
	DEPENDS leechcraft-util-sll leechcraft-util-sys
	)

target_include_directories (leechcraft-azoth-util PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

LC_DEFINE_PLUGIN (
	SRCS
		components/chats/activeentrytracker.cpp
		components/chat/callchatwidget.cpp
		components/chat/chateventsadapter.cpp
		components/chat/chattab.cpp
		components/chat/chattabpartstatemanager.cpp
		components/chat/chattabwebview.cpp
		components/chat/fileofferedpane.cpp
		components/chat/filetransfersection.cpp
		components/chat/msgeditautocompleter.cpp
		components/chat/msgformatterwidget.cpp
		components/chat/richserializer.cpp
		components/chat/textedit.cpp
		components/dialogs/acceptriexdialog.cpp
		components/dialogs/accounthandlerchooserdialog.cpp
		components/dialogs/activitydialog.cpp
		components/dialogs/addcontactdialog.cpp
		components/dialogs/advancedpermchangedialog.cpp
		components/dialogs/bookmarkeditdialog.cpp
		components/dialogs/bookmarksmanagerdialog.cpp
		components/dialogs/drawattentiondialog.cpp
		components/dialogs/filesenddialog.cpp
		components/dialogs/groupeditordialog.cpp
		components/dialogs/groupremovedialog.cpp
		components/dialogs/groupsenddialog.cpp
		components/dialogs/joinconferencedialog.cpp
		components/dialogs/locationdialog.cpp
		components/dialogs/mooddialog.cpp
		components/dialogs/mucinvitedialog.cpp
		components/dialogs/setstatusdialog.cpp
		components/dialogs/shareriexdialog.cpp
		components/dialogs/simpledialog.cpp
		components/dialogs/sslerrorsdialog.cpp
		components/dialogs/userslistwidget.cpp
		components/managers/accountsmanager.cpp
		components/managers/entriesmanager.cpp
		components/managers/messagesmanager.cpp
		components/notifications/accountnotifier.cpp
		components/notifications/entrynotifier.cpp
		components/notifications/notificationsmanager.cpp
		components/notifications/types.cpp
		components/notifications/typingnotifier.cpp
		components/notifications/util.cpp
		components/roster/clmodel.cpp
		components/roster/cltooltipmanager.cpp
		components/roster/contactlistdelegate.cpp
		components/roster/contactslistview.cpp
		components/roster/expansionstatemanager.cpp
		components/roster/keyboardrosterfixer.cpp
		components/roster/mainwidget.cpp
		components/roster/sortfilterproxymodel.cpp
		components/transfers/pendinguploadpaster.cpp
		components/transfers/representationhandler.cpp
		components/transfers/transferjobmanager.cpp
		components/transfers/transfermodelmanager.cpp
		components/transfers/types.cpp
		components/util/entries.cpp
		components/util/dnd.cpp
		components/util/gui.cpp
		components/util/messages.cpp
		components/util/misc.cpp
		components/util/settings.cpp
		components/util/statuschange.cpp
		azoth.cpp
		core.cpp
		chattabsmanager.cpp
		accountslistwidget.cpp
		pluginmanager.cpp
		proxyobject.cpp
		addaccountwizardfirstpage.cpp
		servicediscoverywidget.cpp
		consolewidget.cpp
		callmanager.cpp
		searchwidget.cpp
		actionsmanager.cpp
		accountactions.cpp
		unreadqueuemanager.cpp
		chatstyleoptionmanager.cpp
		microblogstab.cpp
		riexhandler.cpp
		colorlisteditorwidget.cpp
		customstatusesmanager.cpp
		customchatstylemanager.cpp
		coremessage.cpp
		dummymsgmanager.cpp
		serverhistorywidget.cpp
		corecommandsmanager.cpp
		resourcesmanager.cpp
		avatarsmanager.cpp
		avatarsstorage.cpp
		historysyncer.cpp
		sslerrorshandler.cpp
		sslerrorschoicestorage.cpp
		tabbase.cpp
		categoryactions.cpp
		hooksinstance.cpp
	SETTINGS azothsettings.xml
	RESOURCES azothresources.qrc
	QT_COMPONENTS Concurrent Network Sql WebEngineWidgets Widgets Xml ${EXTRA_MULTIMEDIA_LIBRARY}
	LINK_LIBRARIES
		leechcraft-azoth-util
	INSTALL_SHARE
	HAS_TESTS
	)

AddAzothTest (entryidops SRCS util/azoth/tests/entryidopstest.cpp)

install (DIRECTORY interfaces DESTINATION include/leechcraft)

SUBPLUGIN (ABBREV "Build Abbrev for supporting abbreviations")
SUBPLUGIN (ACETAMIDE "Build Acetamide, IRC support for Azoth")
SUBPLUGIN (AUTOIDLER "Build Autoidler for automatic changing of status according to idle time")
SUBPLUGIN (AUTOPASTE "Build Autopaste for automatic pasting of long messages to pastebins")
SUBPLUGIN (BIRTHDAYNOTIFIER "Build Birthday Notifier so you don't miss your contacts' birthdays")
SUBPLUGIN (CHATHISTORY "Build ChatHistory which keeps, well, chat history")
SUBPLUGIN (DEPESTER "Build Depester for ignoring unwanted MUC participants")
SUBPLUGIN (EMBEDMEDIA "Build EmbedMedia  enables embedding different media objects in chat tab")
SUBPLUGIN (HERBICIDE "Build Herbicide, a basic antispam plugin")
SUBPLUGIN (HILI "Build HiLi, plugin for customizing conference highlights")
SUBPLUGIN (ISTERIQUE "Build Isterique, plugin for decapitalizing all-caps text")
SUBPLUGIN (KEESO "Build Keeso for TrAnSfOrMiNg TeXt LiKe ThIs")
SUBPLUGIN (LASTSEEN "Build plugin for keeping track of the date of contacts' being online")
SUBPLUGIN (MODNOK "Build Modnok for rendering and displaying LaTeX formulas")
SUBPLUGIN (MUCOMMANDS "Build Mucommands, the module providing some common conference-oriented commands")
SUBPLUGIN (NATIVEEMOTICONS "Build support for Azoth's own emoticons packs")
SUBPLUGIN (OTROID "Build OTRoid for supporting Off-the-Record messaging" OFF)
SUBPLUGIN (ROSENTHAL "Build Rosenthal, spellchecker plugin for Azoth")
SUBPLUGIN (SARIN "Build Sarin, Tox support for Azoth" OFF)
SUBPLUGIN (SHX "Build ShX, shell command runner")
SUBPLUGIN (STANDARDSTYLES "Build support for standard Azoth styles")
SUBPLUGIN (TRACOLOR "Build support for color-indicating contacts activity tracker")
SUBPLUGIN (XOOX "Build Xoox, the QXmpp-aided XMPP support for Azoth")
SUBPLUGIN (XTAZY "Build Xtazy for publishing current user tune")
