Include(FetchContent)

FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.16.1
)

# cmake/tracy.cmake turns BUILD_SHARED_LIBS on for the whole project. Catch2 honours it, and its
# DLLs would not be next to the test executables, so keep it static (this only affects Tests/).
set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(Catch2)

# Utility function
function(add_test_file test_name)
	add_executable(${test_name} "${test_name}.cpp")

	set_target_properties( ${test_name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ORBITER_BINARY_ROOT_DIR}" )

	target_include_directories(${test_name}
		PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR}
		PRIVATE ${MODULE_COMMON_DIR}
		PRIVATE ${ORBITER_SOURCE_ROOT_DIR}/Src/Module/LuaScript/LuaInterpreter
	)

	target_link_libraries(${test_name}
		${ORBITER_LIB}
		${ORBITER_SDK_LIB}
		lua::lib
		LuaInterpreter
		Catch2::Catch2WithMain
	)

	add_dependencies(${test_name}
		${OrbiterTgt}
		Orbitersdk
		LuaInterpreter
	)

	add_test( 
		NAME ${test_name} 
		COMMAND $<TARGET_FILE:${test_name}>
		WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	)
	set_tests_properties(${test_name} PROPERTIES TIMEOUT 30)
endfunction()

# Utility function for tests that compile selected core sources (listed after
# the test name). Add any other libraries or dependencies required by a test.
function(add_core_test_file test_name)
	add_executable(${test_name} "${test_name}.cpp" ${ARGN})

	set_target_properties( ${test_name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ORBITER_BINARY_ROOT_DIR}" )

	target_include_directories(${test_name}
		PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR}
		PRIVATE ${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter
	)

	target_link_libraries(${test_name} Catch2::Catch2WithMain)

	add_test(
		NAME ${test_name}
		COMMAND $<TARGET_FILE:${test_name}>
		WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	)
	set_tests_properties(${test_name} PROPERTIES TIMEOUT 30)
endfunction()

# Register unit tests
add_core_test_file(Orbiter.ScenarioBasePolicy)
add_test_file(Lua.Interpreter)
add_core_test_file(Collision.CollisionCore
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/CollisionCore.cpp
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/Vecmat.cpp
)
add_core_test_file(Orbiter.Log
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/Log.cpp
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/TimeData.cpp
)
target_link_libraries(Orbiter.Log winmm version)
if(MSVC)
	target_sources(Orbiter.Log PRIVATE Orbiter.Log.manifest)
endif()
add_core_test_file(Orbiter.Config
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/Config.cpp
	${ORBITER_SOURCE_ROOT_DIR}/Src/Orbiter/Vecmat.cpp
)

# Runtime fixtures for verifying the optional Quicksave hook through Orbiter's
# real plugin loading and scenario-save paths. These targets are built for
# Debug acceptance runs but are not installed with Orbiter.
function(add_quicksave_spec_plugin target role)
	add_library(${target} SHARED QuicksaveSpecPlugin.cpp)
	target_include_directories(${target} PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR})
	target_compile_definitions(${target} PRIVATE QUICKSAVE_SPEC_ROLE="${role}")
	target_link_libraries(${target} ${ORBITER_LIB} ${ORBITER_SDK_LIB})
	add_dependencies(${target} ${OrbiterTgt} Orbitersdk)
	set_target_properties(${target} PROPERTIES
		RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_PLUGIN_DIR}
		FOLDER Tests
	)
endfunction()

add_quicksave_spec_plugin(QuicksaveSpecA A)
add_quicksave_spec_plugin(QuicksaveSpecB B)
add_quicksave_spec_plugin(QuicksaveSpecObserver Observer)
add_quicksave_spec_plugin(QuicksaveSpecCopy Copy)
add_quicksave_spec_plugin(QuicksaveSpecSequence Sequence)

add_executable(Quicksave.SpecCheck Quicksave.SpecCheck.cpp)
set_target_properties(Quicksave.SpecCheck PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	FOLDER Tests
)

add_test(NAME Orbiter.Version COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/Orbiter.Version.cmake)
set_tests_properties(Orbiter.Version PROPERTIES TIMEOUT 30)
if(ORBITER_BUILD_XRSOUND)
	add_core_test_file(XRSound.Config
		${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src/XRSoundConfigFileParser.cpp
		${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src/Utils/ConfigFileParser.cpp
	)
	target_include_directories(XRSound.Config
		PRIVATE ${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src
		PRIVATE ${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src/Utils
	)
	target_compile_definitions(XRSound.Config PRIVATE _CRT_SECURE_NO_WARNINGS)
	target_link_libraries(XRSound.Config ${ORBITER_LIB})
	add_dependencies(XRSound.Config ${OrbiterTgt})
	add_test(
		NAME XRSound.Config.StartupAppend
		COMMAND $<TARGET_FILE:XRSound.Config> "[issue38-startup-append]"
		WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	)
	set_tests_properties(XRSound.Config.StartupAppend PROPERTIES TIMEOUT 30)
endif()

if (BUILD_ORBITER_SERVER)

	# Sanity check for scenario tests
	add_test(
		NAME "Scenario.SanityCheck"
		COMMAND $<TARGET_FILE:Orbiter_server> "--scenariox=${CMAKE_SOURCE_DIR}/Scenarios/Delta-glider/Smack!.scn" "--maxframes=60"
		WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	)
	set_tests_properties(Scenario.SanityCheck PROPERTIES TIMEOUT 60)

	# Register scenario tests
	file(GLOB TestScenarios "${CMAKE_SOURCE_DIR}/Scenarios/Tests/*.scn")
	foreach(Scenario ${TestScenarios})
		get_filename_component(test_name ${Scenario} NAME_WE)
		add_test(
			NAME "Scenario.${test_name}"
			COMMAND $<TARGET_FILE:Orbiter_server> "--scenariox=${Scenario}"
			WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
		)
		set_tests_properties(Scenario.${test_name} PROPERTIES TIMEOUT 60)
	endforeach()

endif()

# Real simulator tests require an explicitly selected disposable Debug installation.
foreach(case IN ITEMS 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 reload)
  add_test(NAME "ScenarioBase.${case}"
    COMMAND "${CMAKE_COMMAND}" "-DCASE=${case}" -P "${CMAKE_CURRENT_SOURCE_DIR}/ScenarioBaseIntegration.cmake")
  set_tests_properties("ScenarioBase.${case}" PROPERTIES
    TIMEOUT 30 RESOURCE_LOCK ScenarioBaseCTest SKIP_REGULAR_EXPRESSION "SKIP: set ORBITERXR_SCENARIO_TEST_ROOT")
endforeach()
set_tests_properties(ScenarioBase.reload PROPERTIES DEPENDS ScenarioBase.01)
add_test(NAME ScenarioBase.assertions COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/ScenarioBaseAssertionsTest.cmake")


# Noninstalled runtime fixture for the legacy scenario API.
add_library(ScenarioBaseLegacySpec SHARED ScenarioBaseLegacySpec.cpp)
target_include_directories(ScenarioBaseLegacySpec PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR})
target_link_libraries(ScenarioBaseLegacySpec ${ORBITER_LIB} ${ORBITER_SDK_LIB})
add_dependencies(ScenarioBaseLegacySpec ${OrbiterTgt} Orbitersdk)
set_target_properties(ScenarioBaseLegacySpec PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_PLUGIN_DIR}
  FOLDER Tests
)
add_test(NAME ScenarioBase.legacy COMMAND "${CMAKE_COMMAND}" "-DCASE=legacy" -P "${CMAKE_CURRENT_SOURCE_DIR}/ScenarioBaseIntegration.cmake")
set_tests_properties(ScenarioBase.legacy PROPERTIES
  TIMEOUT 30 RESOURCE_LOCK ScenarioBaseCTest SKIP_REGULAR_EXPRESSION "SKIP: set ORBITERXR_SCENARIO_TEST_ROOT")
