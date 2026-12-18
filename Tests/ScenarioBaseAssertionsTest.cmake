# Copyright (c) OrbiterXR contributors
# Licensed under the MIT License

include("${CMAKE_CURRENT_LIST_DIR}/ScenarioBaseAssertions.cmake")
scenario_has_line("  BASE Brighton Beach:4\n" "${SCENARIO_BASE_PAD_PATTERN}" valid_pad)
scenario_has_line("  BASE Brighton Beach:40\n" "${SCENARIO_BASE_PAD_PATTERN}" partial_pad)
scenario_has_line("  BASE Brighton Beach:\n" "${SCENARIO_BASE_PAD_PATTERN}" absent_pad)
scenario_has_line("  POS 0.0000000 0.0000000\n" "${SCENARIO_BASE_ZERO_PATTERN}" valid_zero)
scenario_has_line("  POS 0.0000000 0.00000001\n" "${SCENARIO_BASE_ZERO_PATTERN}" partial_zero)
scenario_has_line("  POS 0.0000000\n" "${SCENARIO_BASE_ZERO_PATTERN}" absent_lat)
scenario_has_line("  BASE Brighton Beach:3\n" "${SCENARIO_BASE_PAD_PATTERN}" wrong_pad)
if(wrong_pad OR NOT valid_pad OR partial_pad OR absent_pad OR NOT valid_zero OR partial_zero OR absent_lat)
  message(FATAL_ERROR "Scenario line assertions accepted an incomplete value or rejected a complete one")
endif()
