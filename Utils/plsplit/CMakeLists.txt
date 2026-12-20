# Copyright (c) Martin Schweiger
# Licensed under the MIT License

add_executable(plsplit
	plsplit.cpp
)

set_target_properties(plsplit
	PROPERTIES
	LINK_FLAGS "/SUBSYSTEM:CONSOLE"
)

# DxTex.exe goes next to plsplit.exe in whichever per-configuration directory the generator
# picks. POST_BUILD, because that directory is only guaranteed to exist once plsplit is linked.
add_custom_command(
	TARGET plsplit POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/DxTex.exe $<TARGET_FILE_DIR:plsplit>
)

# Installation
install(TARGETS
	plsplit
	RUNTIME
  DESTINATION ${ORBITER_INSTALL_UTILS_DIR}
)
install(FILES DxTex.exe
  DESTINATION ${ORBITER_INSTALL_UTILS_DIR}
)
