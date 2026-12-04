# Unit tests for cmake/OrbiterVersion.cmake. Run with: cmake -P Orbiter.Version.cmake

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/OrbiterVersion.cmake)

# A rejected version ends the CMake process, so each one runs in a child process of this script
if(DEFINED RESOLVE_ONLY)
  orbiter_resolve_version("${RESOLVE_ONLY}")
  return()
endif()

set(self "${CMAKE_CURRENT_LIST_FILE}")

function(expect_resolved version display_name msi_version)
  orbiter_resolve_version("${version}")
  if(NOT ORBITER_DISPLAY_NAME STREQUAL display_name)
    message(SEND_ERROR "'${version}': display name '${ORBITER_DISPLAY_NAME}', expected '${display_name}'")
  endif()
  if(NOT ORBITER_MSI_VERSION STREQUAL msi_version)
    message(SEND_ERROR "'${version}': MSI version '${ORBITER_MSI_VERSION}', expected '${msi_version}'")
  endif()
endfunction()

function(expect_rejected version)
  execute_process(
    COMMAND ${CMAKE_COMMAND} "-DRESOLVE_ONLY=${version}" -P "${self}"
    RESULT_VARIABLE result
    OUTPUT_QUIET
    ERROR_VARIABLE error
  )
  if(result EQUAL 0)
    message(SEND_ERROR "'${version}' was accepted")
  elseif(NOT error MATCHES "ORBITER_VERSION")
    message(SEND_ERROR "'${version}' failed without naming ORBITER_VERSION:\n${error}")
  endif()
endfunction()

expect_resolved("" "OrbiterXR (development)" "")
expect_resolved("2027.1.0" "OrbiterXR 2027.1.0" "27.1.0")
expect_resolved("2027.1.0-beta1" "OrbiterXR 2027.1.0-beta1" "27.1.0")
expect_resolved("2027.12.3-rc.2" "OrbiterXR 2027.12.3-rc.2" "27.12.3")
expect_resolved("2100.0.0" "OrbiterXR 2100.0.0" "0.0.0")
expect_resolved("2027.255.65535" "OrbiterXR 2027.255.65535" "27.255.65535")

expect_rejected("v2027.1.0")
expect_rejected("2027 beta")
expect_rejected("2027.1")
expect_rejected("2027.1.0.4")
expect_rejected("2027.1.0-")
expect_rejected("2027.1.0-beta 1")
expect_rejected("2027.1.0-beta..1")
expect_rejected("2027.01.0")
# MSI ProductVersion caps minor at 255 and build at 65535
expect_rejected("2027.256.0")
expect_rejected("2027.1.65536")
