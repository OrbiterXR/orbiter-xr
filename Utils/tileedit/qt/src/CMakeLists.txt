# Copyright (c) Martin Schweiger
# Licensed under the MIT License

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(CMAKE_VERSION VERSION_LESS "3.7.0")
    set(CMAKE_INCLUDE_CURRENT_DIR ON)
endif()

add_executable(tileedit
	tileedit.cpp
	tileedit.qrc
	cmap.cpp
	colorbar.cpp
	ddsread.cpp
	dlgconfig.cpp
	dlgelevconfig.cpp
	dlgelevexport.cpp
	dlgelevimport.cpp
	dlgsurfimport.cpp
	dxt_io.cpp
	elevtile.cpp
	elv_io.cpp
	imagetools.cpp
	main.cpp
	tile.cpp
	tileblock.cpp
	tilecanvas.cpp
	ZTreeMgr.cpp
	tileedit.ui
	dlgConfig.ui
	dlgElevConfig.ui
	dlgElevExport.ui
	dlgElevImport.ui
	dlgSurfImport.ui
)

add_dependencies(tileedit
	fastdxt
)

target_include_directories(tileedit PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/../extern/libpng/include
	${CMAKE_CURRENT_SOURCE_DIR}/../extern/zlib/include
	${CMAKE_CURRENT_SOURCE_DIR}/../extern/fastdxt
)

target_link_libraries(tileedit
	Qt5::Widgets
	Qt5::Core
	Qt5::Gui
	${CMAKE_CURRENT_SOURCE_DIR}/../extern/zlib/lib/zlib.lib
	${CMAKE_CURRENT_SOURCE_DIR}/../extern/libpng/lib/libpng16_static.lib
	${FASTDXT_LIB}
)

set_target_properties(tileedit
	PROPERTIES
	WIN32_EXECUTABLE true
)

if(MSVC)
  # The sources call min() and max() unqualified and rely on the <windows.h> macros,
  # which the project-wide /DNOMINMAX (see the root CMakeLists.txt) suppresses.
  get_target_property(_tileedit_options tileedit COMPILE_OPTIONS)
  if(_tileedit_options)
    list(REMOVE_ITEM _tileedit_options /DNOMINMAX)
    set_property(TARGET tileedit PROPERTY COMPILE_OPTIONS "${_tileedit_options}")
  endif()
endif()

# deploy the Qt libraries. The staging directory has one subdirectory per configuration
# because multi-config generators share the binary directory between configurations.
add_custom_command(TARGET tileedit
	POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/tmp/$<CONFIG>
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:tileedit> ${CMAKE_CURRENT_BINARY_DIR}/tmp/$<CONFIG>
  COMMAND ${Qt5_DIR}/../../../bin/windeployqt ${CMAKE_CURRENT_BINARY_DIR}/tmp/$<CONFIG>/$<TARGET_FILE_NAME:tileedit>
)

# Installation: the staging directory holds tileedit.exe together with everything windeployqt
# dropped next to it. It only exists after the build, so it must not be globbed at configure time.
install(DIRECTORY
  ${CMAKE_CURRENT_BINARY_DIR}/tmp/$<CONFIG>/
  DESTINATION ${ORBITER_INSTALL_UTILS_DIR}
)
