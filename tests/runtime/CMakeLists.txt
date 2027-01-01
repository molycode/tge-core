# A binary of its own: a runtime starts and ends the log system, whose history the unit tests read.
add_executable(TgeCoreRuntimeTests
	main.cpp
	test_runtime.cpp
)

target_link_libraries(TgeCoreRuntimeTests
	PRIVATE
		GTest::gtest
		Tge::Lifecycle
)

# Private by design, as the module graph is to the unit tests.
target_include_directories(TgeCoreRuntimeTests
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/../../private/module
)

add_test(NAME TgeCoreRuntimeTests COMMAND TgeCoreRuntimeTests)

set_target_properties(TgeCoreRuntimeTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
