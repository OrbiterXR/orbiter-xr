# Runs one scenario test: starts Orbiter and passes on its exit code.
#
#   cmake [-DSCRIPT_SUCCESS_LOG=<text>] -P Scenario.Run.cmake -- <Orbiter.exe> [Orbiter arguments...]
#
# Run it from the build root. Registered by add_scenario_test in CMakeLists.txt.
# With SCRIPT_SUCCESS_LOG, the test passes only if Orbiter.log also contains that text.
#
# This is a script, not a bare Orbiter command, for these reasons:
# - A tree without Kernels/orbiter.bsp cannot start any scenario (the SPICE module exits). The
#   kernels are a ~1.2 GB download that is not in the repository, so the test is skipped rather
#   than failed.
# - Orbiter writes to Orbiter.log, not to stdout, so on failure the end of the log is echoed to
#   make the ctest output self-explanatory.
# - Exit code 0 does not prove that the test script ran: OrbiterMain returns 0 when Orbiter::Create
#   fails, so a script test also has to leave its success line in Orbiter.log.
# - Scenario.cfg moves the scenario folder to Testing/Scenarios, which this script fills with a
#   fresh copy of the repository's Scenarios folder. A normal session close writes the
#   "(Current state)" scenario there, not over the saved flight of a developer in Scenarios/.

# Where Scenario.cfg points ScenarioDir, relative to the build root
set(test_scenario_dir Testing/Scenarios)
# Where Orbiter would save "(Current state)" if ScenarioDir stopped working
set(saved_flight "Scenarios/(Current state).scn")

# The first two arguments are cmake and -P; everything after "--" is the Orbiter command line
set(orbiter_command)
set(after_separator FALSE)
math(EXPR last_arg "${CMAKE_ARGC} - 1")
foreach(i RANGE 0 ${last_arg})
  if(after_separator)
    list(APPEND orbiter_command "${CMAKE_ARGV${i}}")
  elseif("${CMAKE_ARGV${i}}" STREQUAL "--")
    set(after_separator TRUE)
  endif()
endforeach()
if(NOT orbiter_command)
  message(FATAL_ERROR "Usage: cmake [-DSCRIPT_SUCCESS_LOG=<text>] -P Scenario.Run.cmake -- <Orbiter.exe> [arguments...]")
endif()

if(NOT EXISTS Kernels/orbiter.bsp)
  # ctest turns this text into a skip (SKIP_REGULAR_EXPRESSION); a skip does not fail the run
  message("SCENARIO TEST SKIPPED: Kernels/orbiter.bsp is missing. Download Kernels.7z (see COMPILE.md) "
    "and extract it into the Kernels directory of the build tree.")
  return()
endif()

# A hash, or "absent": the file is the developer's, so the test only compares it and never
# writes or removes it
function(saved_flight_state out)
  set(state absent)
  if(EXISTS "${saved_flight}")
    file(SHA256 "${saved_flight}" state)
  endif()
  set(${out} "${state}" PARENT_SCOPE)
endfunction()
saved_flight_state(saved_flight_before)

# Copy from the repository, not from the Scenarios folder of the build tree: that one is only as
# current as the last build, and a developer may have changed it. Start from nothing, so that no
# "(Current state)" or scenario of an earlier test is left over.
file(REMOVE_RECURSE ${test_scenario_dir})
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../Scenarios/" DESTINATION ${test_scenario_dir})

# A scenario may request an isolated planet-texture fixture for deterministic terrain tests.
if(DEFINED PLANET_TEXTURE_FIXTURE)
  if(NOT IS_DIRECTORY "${PLANET_TEXTURE_FIXTURE}")
    message(FATAL_ERROR "Missing planet texture fixture directory: ${PLANET_TEXTURE_FIXTURE}")
  endif()
  set(test_planet_texture_dir "Testing/PlanetTextureFixture")
  file(REMOVE_RECURSE "${test_planet_texture_dir}")
  file(COPY "${PLANET_TEXTURE_FIXTURE}/" DESTINATION "${test_planet_texture_dir}")
  string(REPLACE "/" "\\" planet_texture_config_dir "./${test_planet_texture_dir}/")
endif()

# Optional fixture inputs are copied into the isolated scenario directory.
if(DEFINED FIXTURE_INPUT)
  if(NOT EXISTS "${FIXTURE_INPUT}")
    message(FATAL_ERROR "Missing scenario fixture: ${FIXTURE_INPUT}")
  endif()
  get_filename_component(input_name "${FIXTURE_INPUT}" NAME)
  configure_file("${FIXTURE_INPUT}" "${test_scenario_dir}/${input_name}" COPYONLY)
endif()
if(DEFINED FIXTURE_OUTPUT)
  file(REMOVE "${FIXTURE_OUTPUT}")
endif()

# Orbiter may rewrite the named configuration even with --cfgreadonly.
# Always give it a fresh build-tree copy of the checked-in settings.
file(MAKE_DIRECTORY Testing)
get_filename_component(test_config "Testing/Scenario.cfg" ABSOLUTE)
if(DEFINED PLANET_TEXTURE_FIXTURE)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/Scenario.cfg" shared_config)
  # Config::GetString uses the first matching setting, so fixture values must precede shared defaults.
  file(WRITE "${test_config}"
    "PlanetTexDir = ${planet_texture_config_dir}\n"
    "ElevationMode = 1\n"
    "TileLoadFlags = 1\n"
    "${shared_config}")
else()
  configure_file("${CMAKE_CURRENT_LIST_DIR}/Scenario.cfg" "${test_config}" COPYONLY)
endif()
list(APPEND orbiter_command "--cfgname=${test_config}")

# Stay below the ctest TIMEOUT so that this script, not ctest, ends a hung Orbiter and its
# message below shows up in the output. Orbiter has to be stopped explicitly, otherwise a script
# that fails to exit would leave an Orbiter.exe process running.
# Remove the previous log first: if Orbiter dies before it opens one, the tail printed below
# would otherwise belong to the previous test, and its success line would be taken for this one's
file(REMOVE Orbiter.log)
execute_process(
  COMMAND ${orbiter_command}
  RESULT_VARIABLE result
  TIMEOUT 50
)

set(failures "")
if(NOT result EQUAL 0)
  string(APPEND failures "Orbiter returned: ${result}\n")
elseif(NOT "${SCRIPT_SUCCESS_LOG}" STREQUAL "")
  set(log "")
  if(EXISTS Orbiter.log)
    file(READ Orbiter.log log)
  endif()
  string(FIND "${log}" "${SCRIPT_SUCCESS_LOG}" success_position)
  if(success_position EQUAL -1)
    string(APPEND failures "Orbiter returned 0, but Orbiter.log does not contain the line that the test "
      "script logs when it succeeds, so the script did not run to its end:\n  ${SCRIPT_SUCCESS_LOG}\n")
  endif()
endif()

saved_flight_state(saved_flight_after)
if(NOT saved_flight_after STREQUAL saved_flight_before)
  string(APPEND failures "${saved_flight} was changed by this test (${saved_flight_before} before, "
    "${saved_flight_after} after): Orbiter did not use the ScenarioDir of Scenario.cfg\n")
endif()

if(NOT failures AND DEFINED POST_CHECK)
  set(current "${test_scenario_dir}/(Current state).scn")
  if(NOT EXISTS "${current}" OR NOT EXISTS Orbiter.log)
    string(APPEND failures "Orbiter did not save a scenario or log\n")
  else()
    file(READ "${current}" saved)
    file(READ Orbiter.log log)
    set(CASE "${CHECK_CASE}")
    include("${POST_CHECK}")
    if(DEFINED FIXTURE_OUTPUT)
      get_filename_component(output_dir "${FIXTURE_OUTPUT}" DIRECTORY)
      file(MAKE_DIRECTORY "${output_dir}")
      configure_file("${current}" "${FIXTURE_OUTPUT}" COPYONLY)
    endif()
  endif()
endif()

if(failures)
  if(EXISTS Orbiter.log)
    file(SIZE Orbiter.log log_size)
    math(EXPR tail_offset "${log_size} - 6000")
    if(tail_offset LESS 0)
      set(tail_offset 0)
    endif()
    file(READ Orbiter.log log_tail OFFSET ${tail_offset})
    message("---- end of Orbiter.log ----\n${log_tail}\n----------------------------")
  endif()
  message(FATAL_ERROR "${failures}")
endif()
