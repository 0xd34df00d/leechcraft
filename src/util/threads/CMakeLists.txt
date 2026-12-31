add_util_library (util-threads
	SRCS
		coro/extensions/context.cpp
		coro/asdomdocument.cpp
		coro/corocontext.cpp
		coro/inparallel.cpp
		coro/networkreply.cpp
		coro/networkresult.cpp
		coro/process.cpp
		coro/timer.cpp
		coro/throttle.cpp
		futures.cpp
		workerthreadbase.cpp
	DEPENDS leechcraft-util-sll
	USES Concurrent Network
	)

if (ENABLE_UTIL_TESTS)
	include_directories (${CMAKE_CURRENT_BINARY_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR})
	AddUtilTest (threads_corocallback tests/corocallbacktest.cpp UtilThreadsCoroCallbackTest leechcraft-util-threads)
	AddUtilTest (threads_corochannel tests/corochanneltest.cpp UtilThreadsCoroChannelTest leechcraft-util-threads)
	AddUtilTest (threads_coroeither tests/coroeithertest.cpp UtilThreadsCoroEitherTest leechcraft-util-threads)
	AddUtilTest (threads_coromutex tests/coromutextest.cpp UtilThreadsCoroMutexTest leechcraft-util-threads)
	AddUtilTest (threads_corosignal tests/corosignaltest.cpp UtilThreadsCoroSignalTest leechcraft-util-threads)
	AddUtilTest (threads_corotask tests/corotasktest.cpp UtilThreadsCoroTaskTest leechcraft-util-threads)
	AddUtilTest (threads_corowaitfor tests/corowaitfortest.cpp UtilThreadsCoroWaitForTest leechcraft-util-threads)
	AddUtilTest (threads_futures tests/futurestest.cpp UtilThreadsFuturesTest leechcraft-util-threads)
	AddUtilTest (threads_workerthread tests/workerthreadtest.cpp UtilThreadsWorkerThreadTest leechcraft-util-threads)

	if (ENABLE_UTIL_TESTS_DBUS)
		FindQtLibs (lc_util_threads_corotask_test DBus)
	endif ()
endif ()
