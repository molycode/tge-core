# A second binary, and the split is the point: these need Tge::Initialize where every unit beside them needs nothing
# above core.

add_executable(TgeCoreThreadingTests
	main.cpp
	test_job_group.cpp
	test_parallel_for.cpp
	test_sleepers.cpp
	test_thread_pool.cpp
)

# The web builds no event loop: nothing there waits on sockets.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
	target_sources(TgeCoreThreadingTests PRIVATE test_event_loop.cpp)
endif()

# It reads the resident size from /proc.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	target_sources(TgeCoreThreadingTests PRIVATE test_trim.cpp)
endif()

target_link_libraries(TgeCoreThreadingTests
	PRIVATE
		GTest::gtest
		Tge::Core
)

# Which worker is woken is the pool's own affair; reaching in beats widening a public header.
target_include_directories(TgeCoreThreadingTests
	PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../private/threading
)

add_test(NAME TgeCoreThreadingTests COMMAND TgeCoreThreadingTests)

set_target_properties(TgeCoreThreadingTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
