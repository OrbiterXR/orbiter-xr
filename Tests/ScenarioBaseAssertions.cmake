# Copyright (c) OrbiterXR contributors
# Licensed under the MIT License

set(SCENARIO_BASE_PAD_PATTERN "BASE Brighton Beach:4")
set(SCENARIO_BASE_ZERO_PATTERN "POS 0[.]0+ 0[.]0+")

function(scenario_has_line text pattern out)
  string(REPLACE "\r" "" normalized "${text}")
  if(normalized MATCHES "(^|\n)[ \t]*${pattern}[ \t]*(\n|$)")
    set(${out} TRUE PARENT_SCOPE)
  else()
    set(${out} FALSE PARENT_SCOPE)
  endif()
endfunction()

function(require_scenario_line text pattern description)
  scenario_has_line("${text}" "${pattern}" found)
  if(NOT found)
    message(FATAL_ERROR "Missing ${description}: ${pattern}")
  endif()
endfunction()
