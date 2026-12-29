# ABI baseline: add-ons import from the core by name, so the set of exported names must not change
# unnoticed. Run with:
#   cmake -DLINKER=<link.exe> -DBINARY=<file> -DBASELINE=<file> [-DUPDATE=ON] -P Orbiter.Exports.cmake

cmake_minimum_required(VERSION 3.19)

# The linker CMake already located can dump exports, so dumpbin does not have to be on PATH
function(read_export_names binary outvar)
  execute_process(
    COMMAND "${LINKER}" /dump /exports "${binary}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE dump
    ERROR_VARIABLE dump
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Cannot read the exports of ${binary}:\n${dump}")
  endif()

  # Columns are: ordinal, hint, RVA (blank for a forwarder), name
  set(hex8 "[0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F][0-9A-F]")
  string(REGEX MATCHALL "\n +[0-9]+ +[0-9A-F]+ +(${hex8} +)?[^ \r\n]+" names "${dump}")
  list(TRANSFORM names REPLACE ".* " "")
  list(SORT names)

  # A dump format this script misreads must fail, not produce a shorter list
  list(LENGTH names parsed)
  if(NOT dump MATCHES "([0-9]+) number of names" OR NOT parsed EQUAL CMAKE_MATCH_1)
    message(FATAL_ERROR "Read ${parsed} export names from ${binary}, which disagrees with the dump:\n${dump}")
  endif()
  set(${outvar} "${names}" PARENT_SCOPE)
endfunction()

# Lines of the names in one list that are not in the other
function(format_missing names other prefix outvar)
  if(other)
    list(REMOVE_ITEM names ${other})
  endif()
  list(TRANSFORM names PREPEND "  ${prefix} ")
  list(JOIN names "\n" text)
  set(${outvar} "${text}" PARENT_SCOPE)
endfunction()

read_export_names("${BINARY}" actual)

if(UPDATE)
  list(JOIN actual "\n" text)
  file(WRITE "${BASELINE}" "${text}\n")
  return()
endif()

file(STRINGS "${BASELINE}" expected)
format_missing("${actual}" "${expected}" "+" added)
format_missing("${expected}" "${actual}" "-" removed)
if(added OR removed)
  message(FATAL_ERROR
    " Exports of ${BINARY} differ from ${BASELINE}\n"
    " Added:\n${added}\n"
    " Removed:\n${removed}\n"
    " To accept the change, regenerate the baseline: cmake --build <build dir> --target UpdateExportBaseline")
endif()
