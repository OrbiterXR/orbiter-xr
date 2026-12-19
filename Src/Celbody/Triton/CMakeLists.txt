# Copyright (c) Martin Schweiger
# Licensed under the MIT License

set(CELBODY "Triton")

# Triton was a prebuilt 32-bit module (Triton.dll); its source is not in the repository.
# A 64-bit Orbiter cannot load it, so no module is built or installed and the body follows the Kepler
# elements in its config instead; Triton.cfg has its Module entry commented out, so no load is attempted
# and nothing is logged. TODO: build a 64-bit module once the source is available.

srcdir_to_tgtlist("${CMAKE_CURRENT_SOURCE_DIR}/Config" "${ORBITER_BINARY_CONFIG_DIR}" srclist tgtlist)
add_custom_command(
	OUTPUT ${tgtlist}
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/Config/ ${ORBITER_BINARY_CONFIG_DIR}
	DEPENDS ${srclist}
)
add_custom_target(${CELBODY}
	DEPENDS ${tgtlist}
)
add_dependencies(Sol
	${CELBODY}
)

set_target_properties(${CELBODY}
	PROPERTIES
	FOLDER Celbody
)

# Installation
install(DIRECTORY Config
	DESTINATION ${ORBITER_INSTALL_ROOT_DIR}
)
