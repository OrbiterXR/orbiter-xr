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

# Scenario tests start Orbiter on a scenario whose Lua script (Script/Tests) reports the result with
# oapi.exit(code). They need the SPICE kernels in the build tree (see Scenario.Run.cmake).
#
# --nographics runs Orbiter in its console mode, so no graphics client is attached, whatever
# the configuration activates. That keeps the tests free of GPU, window and D3D9 requirements.
# --cfgname=Scenario.cfg replaces Orbiter.cfg of the build tree, so that a developer's settings
# cannot change a test (see the file), and --cfgreadonly keeps Orbiter from writing it back.
# The same file moves the scenario folder out of the build tree's Scenarios folder, where a normal
# session close would overwrite the developer's saved flight.
# --unpaused starts the session running whatever a configuration says: a paused session would
# stall a script that waits for simulation time.
#
# Do not add --maxframes, --maxsystime or --maxsimtime to a script test: reaching such a limit ends
# the session with exit code 0, so a script that died without calling oapi.exit() would pass.
# A script that never finishes is failed by the 50 s timeout in Scenario.Run.cmake; the ctest
# TIMEOUT below is only a backstop for a hang outside Orbiter.
#
# Exit code 0 is not enough for a script test: Orbiter also exits with 0 when it fails to start, and
# then the script never ran. So every test says what Orbiter.log has to contain after a successful
# run, either SUCCESS_LOG <the line the script logs before oapi.exit(0)> or NO_SUCCESS_LOG for a
# test without such a line. Requiring one of them keeps a new script test from skipping the check.
#
#   add_scenario_test(<name> <scenario> (SUCCESS_LOG <text> | NO_SUCCESS_LOG) [ORBITER_ARGS <Orbiter arguments>...])
function(add_scenario_test test_name scenario)
  cmake_parse_arguments(PARSE_ARGV 2 ARG "NO_SUCCESS_LOG" "SUCCESS_LOG" "ORBITER_ARGS")
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "add_scenario_test(${test_name}): unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(ARG_NO_SUCCESS_LOG AND ARG_SUCCESS_LOG)
    message(FATAL_ERROR "add_scenario_test(${test_name}): use either SUCCESS_LOG or NO_SUCCESS_LOG")
  endif()
  if(NOT ARG_NO_SUCCESS_LOG AND NOT ARG_SUCCESS_LOG)
    message(FATAL_ERROR "add_scenario_test(${test_name}): give SUCCESS_LOG <text> or NO_SUCCESS_LOG")
  endif()

  set(run_options)
  if(ARG_SUCCESS_LOG)
    list(APPEND run_options "-DSCRIPT_SUCCESS_LOG=${ARG_SUCCESS_LOG}")
  endif()
  add_test(
    NAME ${test_name}
    COMMAND ${CMAKE_COMMAND} ${run_options} -P ${CMAKE_CURRENT_SOURCE_DIR}/Scenario.Run.cmake --
      $<TARGET_FILE:${OrbiterTgt}> --nographics --unpaused
      "--cfgname=${CMAKE_CURRENT_SOURCE_DIR}/Scenario.cfg" --cfgreadonly
      "--scenariox=${scenario}" ${ARG_ORBITER_ARGS}
    WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
  )
  set_tests_properties(${test_name} PROPERTIES
    TIMEOUT 60
    LABELS scenario
    SKIP_REGULAR_EXPRESSION "SCENARIO TEST SKIPPED"
    # Every Orbiter instance writes Orbiter.log in the build root, and Scenario.Run.cmake recreates
    # the scenario folder Testing/Scenarios before each run, so two of them must not run at once
    # (ctest --parallel)
    RESOURCE_LOCK orbiter_session
  )
endfunction()

# Sanity check: a stock scenario starts and runs 60 frames. It has no script. --maxframes ends the
# session normally, so this is the test in which Orbiter saves "(Current state)".
add_scenario_test(Scenario.SanityCheck "Delta-glider/Smack!" NO_SUCCESS_LOG ORBITER_ARGS --maxframes=60)

# One test per scenario in Scenarios/Tests. Their scripts log this line right before oapi.exit(0)
set(script_success_log "=== All tests passed ===")
file(GLOB TestScenarios CONFIGURE_DEPENDS "${ORBITER_SOURCE_ROOT_DIR}/Scenarios/Tests/*.scn")
foreach(scenario_file ${TestScenarios})
  # NAME_WLE: a dot in a scenario name must not cut it short
  get_filename_component(scenario ${scenario_file} NAME_WLE)
  set(scenario_args)
  set(success_log "${script_success_log}")
  if(scenario STREQUAL "XRSoundApiTest")
    # Tests the Lua bindings of the XRSound plugin, which is only loaded on request
    if(NOT ORBITER_BUILD_XRSOUND)
      continue()
    endif()
    list(APPEND scenario_args --plugin=XRSound)
    set(success_log "=== XRSound 4.1 Lua binding tests passed ===")
  endif()
  add_scenario_test(Scenario.${scenario} "Tests/${scenario}"
    SUCCESS_LOG "${success_log}"
    ORBITER_ARGS ${scenario_args}
  )
endforeach()

# Test of the harness itself: the script exits with code 1 on purpose, so this passes only if that
# code reaches ctest. A broken exit-code path would turn every failing script test into a pass.
# The scenario is in Scenarios/Tests/Harness so that the glob above does not register it.
# PASS_REGULAR_EXPRESSION rather than WILL_FAIL: WILL_FAIL would also pass on a timeout, a crash
# or an Orbiter that never started, while this requires the script's own log line followed by
# exit code 1. The code must end the line: "returned: 1" alone would also match 10 or 123.
# Without kernels the test is still skipped (SKIP_REGULAR_EXPRESSION wins).
add_scenario_test(Scenario.ExitCodeIsPropagated "Tests/Harness/ExitCodeTest" NO_SUCCESS_LOG)
set_tests_properties(Scenario.ExitCodeIsPropagated PROPERTIES
  PASS_REGULAR_EXPRESSION "ExitCodeTest: exiting with code 1 on purpose.*Orbiter returned: 1([^0-9]|$)"
)

# Real simulator tests require an explicitly selected disposable Debug installation.
foreach(case IN ITEMS 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16 reload)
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
