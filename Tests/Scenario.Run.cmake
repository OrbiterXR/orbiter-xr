# Runs one scenario test: starts Orbiter and passes on its exit code.
#
#   cmake -P Scenario.Run.cmake -- <Orbiter.exe> [Orbiter arguments...]
#
# Run it from the build root. Registered by add_scenario_test in CMakeLists.txt.
#
# This is a script, not a bare Orbiter command, for two reasons:
# - A tree without Kernels/orbiter.bsp cannot start any scenario (the SPICE module exits). The
#   kernels are a ~1.2 GB download that is not in the repository, so the test is skipped rather
#   than failed.
# - Orbiter writes to Orbiter.log, not to stdout, so on failure the end of the log is echoed to
#   make the ctest output self-explanatory.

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
  message(FATAL_ERROR "Usage: cmake -P Scenario.Run.cmake -- <Orbiter.exe> [arguments...]")
endif()

if(NOT EXISTS Kernels/orbiter.bsp)
  # ctest turns this text into a skip (SKIP_REGULAR_EXPRESSION); a skip does not fail the run
  message("SCENARIO TEST SKIPPED: Kernels/orbiter.bsp is missing. Download Kernels.7z (see COMPILE.md) "
    "and extract it into the Kernels directory of the build tree.")
  return()
endif()

# Stay below the ctest TIMEOUT so that this script, not ctest, ends a hung Orbiter and its
# message below shows up in the output. Orbiter has to be stopped explicitly, otherwise a script
# that fails to exit would leave an Orbiter.exe process running.
# Remove the previous log first: if Orbiter dies before it opens one, the tail printed below
# would otherwise belong to the previous test
file(REMOVE Orbiter.log)
execute_process(
  COMMAND ${orbiter_command}
  RESULT_VARIABLE result
  TIMEOUT 50
)

if(NOT result EQUAL 0)
  if(EXISTS Orbiter.log)
    file(SIZE Orbiter.log log_size)
    math(EXPR tail_offset "${log_size} - 6000")
    if(tail_offset LESS 0)
      set(tail_offset 0)
    endif()
    file(READ Orbiter.log log_tail OFFSET ${tail_offset})
    message("---- end of Orbiter.log ----\n${log_tail}\n----------------------------")
  endif()
  message(FATAL_ERROR "Orbiter returned: ${result}")
endif()
