# Pure-logic units: decided from plain values alone, so they need no engine bring-up. That is what lets core
# prove them with nothing above core in the build, and it is why the threading suite is a separate binary --
# CJobGroup and ParallelFor need the scheduler running.

if(NOT TARGET GTest::gtest)
	find_package(GTest 1.14 REQUIRED)
	message(STATUS "[TgeCore] GTest (unit tests): package ${GTest_VERSION} from ${GTest_DIR}")
else()
	message(STATUS "[TgeCore] GTest (unit tests): already provided")
endif()

add_executable(TgeCoreUnitTests
	main.cpp
	test_event_system.cpp
	test_exposure_curve.cpp
	test_flicker.cpp
	test_guid.cpp
	test_hash_name.cpp
	test_intersection.cpp
	test_json.cpp
	test_ktx2_format.cpp
	test_normal_matrix.cpp
	test_reflection.cpp
	test_serialization.cpp
	test_sin_cos.cpp
	test_type_schema.cpp
	test_vertex_packing.cpp
	test_transform_decompose.cpp
	test_command_args.cpp
	test_command_registry.cpp
	test_descriptions.cpp
	test_module_graph.cpp
	test_mpsc_queue.cpp
	test_verify.cpp
	test_wind.cpp
)

# These start threads of their own, which a build without threads cannot.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten" OR TGE_WEB_THREADS)
	target_sources(TgeCoreUnitTests PRIVATE test_event_system_threads.cpp test_mpsc_queue_threads.cpp)
endif()

# A browser's frame loop is no call a test can wait for: tests/frame_loop runs one under Node.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
	target_sources(TgeCoreUnitTests PRIVATE test_frame_loop.cpp)
endif()

# The listener test drives the log system itself, so a build without one has nothing for it to assert on.
if(TGE_ENABLE_LOGGING)
	target_sources(TgeCoreUnitTests PRIVATE test_log_listener.cpp)
endif()

# The colour test puts a file and a terminal of its own under the program's outputs, by calls that of the platforms
# built here only Linux has.
if(TGE_ENABLE_LOGGING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
	target_sources(TgeCoreUnitTests PRIVATE test_log_color.cpp)
endif()

# The harness's own proof, so only where the harness is provided.
if(TGE_ENABLE_LOGGING AND TARGET Tge::Testing)
	target_sources(TgeCoreUnitTests PRIVATE test_expected_log.cpp)
	target_link_libraries(TgeCoreUnitTests PRIVATE Tge::Testing)
endif()

target_link_libraries(TgeCoreUnitTests
	PRIVATE
		GTest::gtest
		Tge::Events
		Tge::Exposure
		Tge::Light
		Tge::Math
		Tge::Model
		Tge::Command
		Tge::Logging
		Tge::Lifecycle
		Tge::Json
		Tge::Serialization
		Tge::Water
		Tge::Wind
)

# The dispatcher and the module graph are private by design; reaching in beats widening a public header.
target_include_directories(TgeCoreUnitTests
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/../../private/events
		${CMAKE_CURRENT_SOURCE_DIR}/../../private/module
)

add_test(NAME TgeCoreUnitTests COMMAND TgeCoreUnitTests)

set_target_properties(TgeCoreUnitTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
