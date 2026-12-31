include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/tge_module_package.cmake)

TgeVerifyDeclaredVersion(${CMAKE_CURRENT_SOURCE_DIR}/private/module/module_id.cpp ${PROJECT_VERSION})

# Events ships inside this package, so it cannot version independently of it.
TgeVerifyDeclaredVersion(${CMAKE_CURRENT_SOURCE_DIR}/private/events/module_id.cpp ${PROJECT_VERSION})
TgeVerifyDeclaredVersion(${CMAKE_CURRENT_SOURCE_DIR}/private/assets/module_id.cpp ${PROJECT_VERSION})

# Recorded in the package config so a consumer can see which contract the installed binaries speak.
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/public/tge/module/module.hpp moduleContractSource)

if(NOT moduleContractSource MATCHES "ModuleContractVersion\\{ *([0-9]+) *\\}")
	message(FATAL_ERROR "tge-core: no ModuleContractVersion literal found in module.hpp")
endif()

set(TGE_MODULE_CONTRACT_VERSION ${CMAKE_MATCH_1})

set(tgeCoreTargets
	TgeBase
	TgeLogging
	TgeMemory
	TgeMath
	TgeThreading
	TgeInit
	TgeCommand
	TgeProfiling
	TgeModule
	TgeLifecycle
	TgeEventsPublic
	TgeEvents
	TgeAssetsPublic
	TgeGeometry
	TgeJson
	TgeReflection
	TgeSerialization
	TgeMaterial
	TgeEntity
	TgeLight
	TgeProbe
	TgeParticles
	TgeWind
	TgeWater
	TgeTerrain
	TgeExposure
	TgeSurface
	TgeUiDraw
	TgeModel
	TgeCore
)

TgeSetExportNames(${tgeCoreTargets})

install(TARGETS
		TgeBase
		TgeLogging
		TgeMemory
		TgeMath
		TgeThreading
		TgeInit
		TgeCommand
		TgeProfiling
		TgeModule
		TgeLifecycle
		TgeEventsPublic
		TgeEvents
		TgeAssetsPublic
		TgeGeometry
		TgeJson
		TgeReflection
		TgeSerialization
		TgeMaterial
		TgeEntity
		TgeLight
		TgeProbe
		TgeParticles
		TgeWind
		TgeWater
		TgeTerrain
		TgeExposure
		TgeSurface
		TgeUiDraw
		TgeModel
		TgeCore
	EXPORT TgeCoreTargets
	ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
	LIBRARY  DESTINATION ${CMAKE_INSTALL_LIBDIR}
	RUNTIME  DESTINATION ${CMAKE_INSTALL_BINDIR}
	INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# Built on Linux, Windows and the web only.
if(TARGET TgeIO)
	TgeSetExportNames(TgeIO)

	install(TARGETS TgeIO
		EXPORT TgeCoreTargets
		ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
		INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	)

	# The link options TgeIO exports name it.
	if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
		install(FILES private/io/web/user_folders.js DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TgeCore)
	endif()
endif()

# Built only as the global allocator.
if(TARGET rpmalloc)
	install(TARGETS rpmalloc
		EXPORT TgeCoreTargets
		ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
	)
endif()

# Built on Linux and Windows only.
if(TARGET TgeProcess)
	TgeSetExportNames(TgeProcess)

	install(TARGETS TgeProcess
		EXPORT TgeCoreTargets
		ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
		INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	)
endif()

install(DIRECTORY public/tge
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	FILES_MATCHING PATTERN "*.hpp"
)

# The generated flag header travels with the package: an installed consumer must see the same flags the
# vendored one does, which is the whole point of generating it.
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/generated/tge/config.hpp
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tge
)

# glm reaches consumers through tge/math/glm_include.hpp, so it must travel with the package.
install(DIRECTORY external/glm/glm
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	FILES_MATCHING PATTERN "*.hpp" PATTERN "*.inl" PATTERN "*.h"
)

install(EXPORT TgeCoreTargets
	FILE      TgeCoreTargets.cmake
	NAMESPACE Tge::
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TgeCore
)

# Its own export set, so TgeCoreTargets.cmake is byte-identical whether the harness was built -- one Core
# version installing two different packages would make the packaging gate's interface digest meaningless.
if(TARGET TgeTesting)
	TgeSetExportNames(TgeTesting)

	install(TARGETS TgeTesting
		EXPORT TgeCoreTestingTargets
		INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
	)

	install(EXPORT TgeCoreTestingTargets
		FILE      TgeCoreTestingTargets.cmake
		NAMESPACE Tge::
		DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TgeCore
	)
endif()

configure_package_config_file(
	${CMAKE_CURRENT_SOURCE_DIR}/cmake/TgeCoreConfig.cmake.in
	${CMAKE_CURRENT_BINARY_DIR}/TgeCoreConfig.cmake
	INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TgeCore
)

# SameMajorVersion mirrors Satisfies() in tge/module/version.hpp, so the build-time and load-time
# constraints cannot drift into disagreeing about what "compatible" means.
write_basic_package_version_file(
	${CMAKE_CURRENT_BINARY_DIR}/TgeCoreConfigVersion.cmake
	VERSION ${PROJECT_VERSION}
	COMPATIBILITY SameMajorVersion
)

install(FILES
		${CMAKE_CURRENT_BINARY_DIR}/TgeCoreConfig.cmake
		${CMAKE_CURRENT_BINARY_DIR}/TgeCoreConfigVersion.cmake
		${CMAKE_CURRENT_SOURCE_DIR}/cmake/tge_module_package.cmake
		${CMAKE_CURRENT_SOURCE_DIR}/cmake/external.cmake
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TgeCore
)
