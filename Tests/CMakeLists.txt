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
add_core_test_file(Orbiter.VesselCallbacks)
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

# The export table is a PE concept, and the script reads it with the MSVC linker
if(MSVC)
	set(export_baseline_args
		"-DLINKER=${CMAKE_LINKER}"
		"-DBINARY=$<TARGET_FILE:${OrbiterTgt}>"
		"-DBASELINE=${CMAKE_CURRENT_SOURCE_DIR}/Orbiter.Exports.txt"
	)
	add_test(NAME Orbiter.Exports
		COMMAND ${CMAKE_COMMAND} ${export_baseline_args} -P ${CMAKE_CURRENT_SOURCE_DIR}/Orbiter.Exports.cmake
	)
	set_tests_properties(Orbiter.Exports PROPERTIES TIMEOUT 30)
	add_custom_target(UpdateExportBaseline
		COMMAND ${CMAKE_COMMAND} ${export_baseline_args} -DUPDATE=ON -P ${CMAKE_CURRENT_SOURCE_DIR}/Orbiter.Exports.cmake
		VERBATIM
	)
	add_dependencies(UpdateExportBaseline ${OrbiterTgt})
endif()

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

	add_core_test_file(XRSound.Looping
		${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src/ISound.cpp
	)
	target_include_directories(XRSound.Looping PRIVATE ${ORBITER_SOURCE_ROOT_DIR}/Sound/XRSound/src)
	target_compile_definitions(XRSound.Looping PRIVATE _CRT_SECURE_NO_WARNINGS)
	target_link_libraries(XRSound.Looping ${ORBITER_LIB})
	add_dependencies(XRSound.Looping ${OrbiterTgt})
endif()

# Scenario tests start Orbiter on a scenario whose Lua script (Script/Tests) reports the result with
# oapi.exit(code). They need the SPICE kernels in the build tree (see Scenario.Run.cmake).
#
# --nographics runs Orbiter in its console mode, so no graphics client is attached, whatever
# the configuration activates. That keeps the tests free of GPU, window and D3D9 requirements.
# The launcher copies Scenario.cfg into the build tree for --cfgname, so that a developer's settings
# cannot change a test and any writes affect only the disposable copy.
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
#   add_scenario_test(<name> <scenario> (SUCCESS_LOG <text> | NO_SUCCESS_LOG)
#     [FIXTURE_INPUT <scenario file>] [FIXTURE_OUTPUT <saved file>]
#     [POST_CHECK <CMake script> CHECK_CASE <case>]
#     [PLANET_TEXTURE_FIXTURE <directory>] [ORBITER_ARGS <Orbiter arguments>...])
# Fixture inputs are copied into the isolated scenario directory. Post-checks receive
# saved, log and CASE, and a fixture output is copied only after the check succeeds. A planet
# texture fixture is copied to a disposable path in the build tree before Orbiter starts; its
# configuration settings apply to that run only.
function(add_scenario_test test_name scenario)
  cmake_parse_arguments(PARSE_ARGV 2 ARG "NO_SUCCESS_LOG" "SUCCESS_LOG;FIXTURE_INPUT;FIXTURE_OUTPUT;POST_CHECK;CHECK_CASE;PLANET_TEXTURE_FIXTURE" "ORBITER_ARGS")
  foreach(option IN ITEMS SUCCESS_LOG FIXTURE_INPUT FIXTURE_OUTPUT POST_CHECK CHECK_CASE PLANET_TEXTURE_FIXTURE)
    if(option IN_LIST ARGV AND (NOT DEFINED ARG_${option} OR "${ARG_${option}}" STREQUAL ""))
      message(FATAL_ERROR "add_scenario_test(${test_name}): ${option} needs a value")
    endif()
  endforeach()
  if((ARG_POST_CHECK AND NOT ARG_CHECK_CASE) OR (ARG_CHECK_CASE AND NOT ARG_POST_CHECK)
      OR (ARG_FIXTURE_OUTPUT AND NOT ARG_POST_CHECK))
    message(FATAL_ERROR "add_scenario_test(${test_name}): post-check and case are required for checked output")
  endif()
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
  foreach(option IN ITEMS FIXTURE_INPUT FIXTURE_OUTPUT POST_CHECK CHECK_CASE PLANET_TEXTURE_FIXTURE)
    if(ARG_${option})
      list(APPEND run_options "-D${option}=${ARG_${option}}")
    endif()
  endforeach()
  add_test(
    NAME ${test_name}
    COMMAND ${CMAKE_COMMAND} ${run_options} -P ${CMAKE_CURRENT_SOURCE_DIR}/Scenario.Run.cmake --
      $<TARGET_FILE:${OrbiterTgt}> --nographics --unpaused
      --cfgreadonly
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
  if(scenario STREQUAL "SurfaceElevationTest")
    # On-disk level 04 maps to internal level 0, so its two longitude files cover each hemisphere.
    add_scenario_test(Scenario.SurfaceElevationTest "Tests/SurfaceElevationTest"
      SUCCESS_LOG "${script_success_log}"
      PLANET_TEXTURE_FIXTURE "${CMAKE_CURRENT_SOURCE_DIR}/SurfaceElevationTestTextures"
      ORBITER_ARGS --fixedstep=0.01
    )
    continue()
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

# VESSELEXT test vessel. Its class and scenario are fixtures rather than files in Config and
# Scenarios, which are installed as a whole while this module is not.
add_library(VesselExtTest SHARED VesselExtTest.cpp)
target_include_directories(VesselExtTest PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR})
target_link_libraries(VesselExtTest ${ORBITER_LIB} ${ORBITER_SDK_LIB})
add_dependencies(VesselExtTest ${OrbiterTgt} Orbitersdk)
set_target_properties(VesselExtTest PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_VESSEL_DIR}
  FOLDER Tests
)
configure_file(Fixtures/VesselExt/VesselExtTest.cfg
  "${ORBITER_BINARY_CONFIG_DIR}/Vessels/VesselExtTest.cfg" COPYONLY)
# The fixed step makes the number of frames, and so of step callbacks, independent of the machine
add_scenario_test(Scenario.VesselExt "VesselExtTest"
  SUCCESS_LOG "VesselExtTest: all callbacks passed"
  FIXTURE_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/Fixtures/VesselExt/VesselExtTest.scn"
  ORBITER_ARGS --fixedstep=0.1
)

# VESSEL4 test vessel using the optional registration of VesselCallbackAPI.h
add_library(VesselLegacyCallbackTest SHARED VesselLegacyCallbackTest.cpp)
target_include_directories(VesselLegacyCallbackTest PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR})
target_link_libraries(VesselLegacyCallbackTest ${ORBITER_LIB} ${ORBITER_SDK_LIB})
add_dependencies(VesselLegacyCallbackTest ${OrbiterTgt} Orbitersdk)
set_target_properties(VesselLegacyCallbackTest PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_VESSEL_DIR}
  FOLDER Tests
)
configure_file(Fixtures/VesselLegacyCallback/VesselLegacyCallbackTest.cfg
  "${ORBITER_BINARY_CONFIG_DIR}/Vessels/VesselLegacyCallbackTest.cfg" COPYONLY)
add_scenario_test(Scenario.VesselLegacyCallbacks "VesselLegacyCallbackTest"
  SUCCESS_LOG "VesselLegacyCallbackTest: all callbacks passed"
  FIXTURE_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/Fixtures/VesselLegacyCallback/VesselLegacyCallbackTest.scn"
  ORBITER_ARGS --fixedstep=0.1
)
# An import of a registration entry point would keep the module from loading on an Orbiter without
# it, which no test against this build's Orbiter.exe can notice
if(MSVC)
  add_test(NAME Vessel.LegacyCallbackImports
    COMMAND "${CMAKE_LINKER}" /dump /imports "$<TARGET_FILE:VesselLegacyCallbackTest>")
  set_tests_properties(Vessel.LegacyCallbackImports PROPERTIES
    TIMEOUT 30
    PASS_REGULAR_EXPRESSION "VESSEL4@@"
    FAIL_REGULAR_EXPRESSION "VESSELEXT;VesselCallback"
  )
endif()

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
# Each case runs through the same isolated simulator launcher as other scenarios.
set(base_saved "${ORBITER_BINARY_ROOT_DIR}/Testing/ScenarioBase/saved-01.scn")
foreach(case IN ITEMS 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15 16 reload legacy)
  set(fixture_case "${case}")
  set(base_args)
  if(case STREQUAL "reload")
    set(input "${base_saved}")
  else()
    if(case STREQUAL "legacy")
      set(fixture_case 05)
    endif()
    if(case MATCHES "^(legacy|15|16)$")
      list(APPEND base_args --plugin=ScenarioBaseLegacySpec)
    endif()
    file(GLOB inputs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ScenarioBasePolicyFixtures/${fixture_case} - *.scn")
    list(LENGTH inputs count)
    if(NOT count EQUAL 1)
      message(FATAL_ERROR "Expected one scenario fixture for ${fixture_case}")
    endif()
    list(GET inputs 0 input)
  endif()
  set(output_option)
  if(case STREQUAL "01")
    set(output_option FIXTURE_OUTPUT "${base_saved}")
  endif()
  get_filename_component(input_name "${input}" NAME_WLE)
  add_scenario_test(ScenarioBase.${case} "${input_name}" NO_SUCCESS_LOG
    FIXTURE_INPUT "${input}" ${output_option}
    POST_CHECK "${CMAKE_CURRENT_SOURCE_DIR}/ScenarioBaseIntegration.cmake" CHECK_CASE "${case}"
    ORBITER_ARGS --maxframes=60 ${base_args})
endforeach()
set_tests_properties(ScenarioBase.01 PROPERTIES FIXTURES_SETUP scenario_base_saved)
set_tests_properties(ScenarioBase.reload PROPERTIES FIXTURES_REQUIRED scenario_base_saved)
