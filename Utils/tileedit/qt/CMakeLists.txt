# Copyright (c) Martin Schweiger
# Licensed under the MIT License

set(FASTDXT_LIB $<TARGET_FILE:fastdxt>)

# Qt5 is optional: tileedit is only built when it is found. To enable it, add a
# Qt5 installation to CMAKE_PREFIX_PATH (or set Qt5_DIR).
find_package(Qt5 QUIET COMPONENTS Widgets Core Gui)

if(Qt5_FOUND)
	add_subdirectory(extern/fastdxt)
	add_subdirectory(src)
else()
  message(STATUS "Qt5 not found: not building tileedit (add a Qt5 installation to CMAKE_PREFIX_PATH to enable it)")
endif()
