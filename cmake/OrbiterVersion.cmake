# Only release builds pass ORBITER_VERSION; every other build is a development build.
#
# orbiter_resolve_version(<version>) validates <version> (MAJOR.MINOR.PATCH[-prerelease], or empty)
# and sets in the caller's scope:
#   ORBITER_DISPLAY_NAME  "OrbiterXR <version>", or "OrbiterXR (development)" for an empty version
#   ORBITER_MSI_VERSION   YY.MINOR.PATCH for the WIX installer, or empty for an empty version
function(orbiter_resolve_version version)
  if(version STREQUAL "")
    set(ORBITER_DISPLAY_NAME "OrbiterXR (development)" PARENT_SCOPE)
    set(ORBITER_MSI_VERSION "" PARENT_SCOPE)
    return()
  endif()

  # Leading zeros are rejected so that every version has exactly one spelling
  set(number "(0|[1-9][0-9]*)")
  if(NOT version MATCHES "^${number}\\.${number}\\.${number}(-[0-9A-Za-z]+(\\.[0-9A-Za-z]+)*)?$")
    message(FATAL_ERROR "ORBITER_VERSION '${version}' must be MAJOR.MINOR.PATCH[-prerelease], e.g. 2027.1.0-beta1")
  endif()
  set(major ${CMAKE_MATCH_1})
  set(minor ${CMAKE_MATCH_2})
  set(patch ${CMAKE_MATCH_3})

  # MSI ProductVersion is numeric only, with major and minor at most 255 and build at most 65535:
  # the year-based major is cut to two digits and the prerelease suffix is dropped
  if(minor GREATER 255 OR patch GREATER 65535)
    message(FATAL_ERROR "ORBITER_VERSION '${version}' does not fit an MSI ProductVersion: MINOR must be at most 255 and PATCH at most 65535")
  endif()
  math(EXPR msi_major "${major} % 100")

  set(ORBITER_DISPLAY_NAME "OrbiterXR ${version}" PARENT_SCOPE)
  set(ORBITER_MSI_VERSION "${msi_major}.${minor}.${patch}" PARENT_SCOPE)
endfunction()
