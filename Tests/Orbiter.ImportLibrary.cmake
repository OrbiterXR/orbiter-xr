# Add-on projects link the core by the file name Orbiter.lib, so the library in the SDK folder has to
# import from the module that contains the core. Run with:
#   cmake -DLINKER=<link.exe> -DLIBRARY=<file> -DMODULE=<file name> -P Orbiter.ImportLibrary.cmake

cmake_minimum_required(VERSION 3.19)

execute_process(
  COMMAND "${LINKER}" /dump /headers "${LIBRARY}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE dump
  ERROR_VARIABLE dump
)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "Cannot read ${LIBRARY}:\n${dump}")
endif()

string(REGEX MATCHALL "DLL name +: [^\r\n]+" modules "${dump}")
list(TRANSFORM modules REPLACE "^DLL name +: " "")
list(REMOVE_DUPLICATES modules)
if(NOT modules STREQUAL MODULE)
  message(FATAL_ERROR "${LIBRARY} imports from '${modules}', expected '${MODULE}'")
endif()
