# A binary of its own, as Tge::Terrain stays outside Tge::Core.
add_executable(TgeCoreTerrainTests
	main.cpp
	dab.cpp
	field_source.cpp
	ground.cpp
	same_ground.cpp
	test_edit.cpp
	test_height_field.cpp
	test_kinds.cpp
	test_level_gaps.cpp
	test_node_samples.cpp
	test_raycast.cpp
	test_terrain_stream.cpp
)

target_link_libraries(TgeCoreTerrainTests
	PRIVATE
		GTest::gtest
		Tge::Init
		Tge::Terrain
)

add_test(NAME TgeCoreTerrainTests COMMAND TgeCoreTerrainTests)

set_target_properties(TgeCoreTerrainTests PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)
