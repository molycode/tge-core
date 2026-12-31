# A binary of its own, like the threading suite: the folder watch runs on an event loop, which needs Tge::Initialize.

add_executable(TgeCoreIOTests
	environment.cpp
	main.cpp
	test_append_to_file.cpp
	test_file_reader.cpp
	test_get_file_stamp.cpp
	test_read_whole_file.cpp
	test_support.cpp
	test_user_folder.cpp
	test_write_file_atomically.cpp
)

# The web has none of these, and its file system no hard links.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
	target_sources(TgeCoreIOTests
		PRIVATE
			native/test_write_file_atomically.cpp
			test_directory_watch.cpp
			test_file.cpp
			test_is_busy.cpp
	)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
	target_sources(TgeCoreIOTests
		PRIVATE
			windows/environment.cpp
			windows/test_read_whole_file.cpp
			windows/test_user_folder.cpp
			windows/test_write_file_atomically.cpp
	)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	target_sources(TgeCoreIOTests
		PRIVATE
			linux/test_read_whole_file.cpp
			linux/test_user_folder.cpp
			posix/environment.cpp
			posix/test_write_file_atomically.cpp
	)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
	target_sources(TgeCoreIOTests
		PRIVATE
			posix/environment.cpp
			posix/test_write_file_atomically.cpp
			web/test_read_whole_file.cpp
			web/test_user_folder.cpp
	)
else()
	message(FATAL_ERROR "TgeCoreIOTests: no special file to read for ${CMAKE_SYSTEM_NAME}")
endif()

target_link_libraries(TgeCoreIOTests
	PRIVATE
		GTest::gtest
		Tge::Core
)

target_include_directories(TgeCoreIOTests
	PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)

add_test(NAME TgeCoreIOTests COMMAND TgeCoreIOTests)

set_target_properties(TgeCoreIOTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
