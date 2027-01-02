# A binary of its own, as Tge::Water stays outside Tge::Core.
add_executable(TgeCoreWaterTests
	main.cpp
	direct_sea.cpp
	test_shallows.cpp
	test_spectrum.cpp
	test_wave_field.cpp
	test_wave_motion.cpp
)

target_link_libraries(TgeCoreWaterTests
	PRIVATE
		GTest::gtest
		Tge::Init
		Tge::Water
)

add_test(NAME TgeCoreWaterTests COMMAND TgeCoreWaterTests)

set_target_properties(TgeCoreWaterTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
