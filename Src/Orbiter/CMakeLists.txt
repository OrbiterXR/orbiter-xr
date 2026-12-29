# Copyright (c) Martin Schweiger
# Licensed under the MIT License

# SAFESEH linker flag must be turned off because the DX7 libraries don't support it'
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -SAFESEH:NO")
FetchContent_MakeAvailable(imgui)
FetchContent_MakeAvailable(implot)

# Sources of the core
set(common_src
# General source files
	Astro.cpp
	Camera.cpp
	cmdline.cpp
	Config.cpp
	console_ng.cpp
	Element.cpp
	elevmgr.cpp
	Help.cpp
	Input.cpp
	Keymap.cpp
	LightEmitter.cpp
	Mesh.cpp
	Nav.cpp
	Orbiter.cpp
	CoreVersion.cpp
	PlaybackEd.cpp
	Psys.cpp
	Script.cpp
	Shadow.cpp
	State.cpp
	Vecmat.cpp
	VectorMap.cpp
    ConsoleManager.cpp
	TimeData.cpp
# Launchpad
	Launchpad.cpp
	LpadTab.cpp
	TabAbout.cpp
	TabExtra.cpp
	TabModule.cpp
	TabOptions.cpp
	TabScenario.cpp
	TabVideo.cpp
# Dialogs
	CustomControls.cpp
	DialogWin.cpp
	DlgCamera.cpp
	DlgCapture.cpp
	DlgFocus.cpp
	DlgFunction.cpp
	DlgHelp.cpp
	DlgInfo.cpp
	DlgMap.cpp
	DlgMenuCfg.cpp
	DlgMgr.cpp
	DlgOptions.cpp
	DlgRecorder.cpp
	DlgTacc.cpp
	htmlctrl.c
	Select.cpp
	OptionsPages.cpp
# Body classes
	Body.cpp
	BodyIntegrator.cpp
	PinesGrav.cpp
	Celbody.cpp
	Planet.cpp
	Rigidbody.cpp
	Star.cpp
# Vessel classes
	FlightRecorder.cpp
	CollisionCore.cpp
	SuperVessel.cpp
	Vessel.cpp
	Vesselbase.cpp
	Vesselstatus.cpp
# Surface base classes
	Base.cpp
	Baseobj.cpp
# Cockpit classes
	Defpanel.cpp
	hud.cpp
	MenuInfoBar.cpp
	Pane.cpp
	Panel.cpp
	Panel2D.cpp
	VCockpit.cpp
# MFD classes
	Mfd.cpp
	MfdAlign.cpp
	MfdComms.cpp
	MfdDocking.cpp
	MfdHsi.cpp
	MfdLanding.cpp
	MfdMap.cpp
	MfdMap_old.cpp
	MfdOrbit.cpp
	MfdSurface.cpp
	MfdSync.cpp
	MfdTransfer.cpp
	MfdUser.cpp
# API implementations
	CamAPI.cpp
	CelSphereAPI.cpp
	DrawAPI.cpp
	GraphicsAPI.cpp
	MFDAPI.cpp
	ModuleAPI.cpp
	OrbiterAPI.cpp
# Graphics utils
	D3d7util.cpp
	D3dmath.cpp
	Di7frame.cpp
# Utils
	Log.cpp
	Memstat.cpp
	Util.cpp
	ZTreeMgr.cpp
# Resources
	Orbiter.rc
	Orbiter.ico
	${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
)

set(Orbiter_includes
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_SOURCE_DIR}/Orbitersdk/include
	${CMAKE_SOURCE_DIR}/OVP
	${CMAKE_CURRENT_BINARY_DIR}
	${HTMLHELP_INCLUDE_DIR}
)

set(Orbiter_common_libs
	Winmm.dll
	comctl32.lib
	UxTheme.lib
	version.lib
	zlib
	${HTMLHELP_LIB}
	$<TARGET_FILE:Orbitersdk>
	$<TARGET_FILE:DlgCtrl>
)
set(Orbiter_libs
	dxguid.lib
	dinput8.lib
)

set(Orbiter_depends
	Orbitersdk
	DlgCtrl
)

# Orbiter executable (graphics server version)
if(ORBITER_CORE_DLL)
  add_library(${OrbiterCoreTgt} SHARED ${common_src} DllMain.cpp)
  add_executable(${OrbiterTgt} WinMain.cpp Launcher.rc)
else()
  add_executable(${OrbiterTgt} ${common_src} WinMain.cpp)
  # WinMain.cpp is linked into the module that exports OrbiterMain, so it must not import it
  set_source_files_properties(WinMain.cpp PROPERTIES COMPILE_DEFINITIONS OAPI_IMPLEMENTATION)
endif()

set(ORB_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/CoreVersion.generated.h")
add_custom_target(OrbiterVersionInfo
	COMMAND ${CMAKE_COMMAND} -DOUTPUT_FILE=${ORB_VERSION_HEADER} -P ${CMAKE_CURRENT_SOURCE_DIR}/GenerateCoreVersion.cmake
	BYPRODUCTS ${ORB_VERSION_HEADER}
	DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/GenerateCoreVersion.cmake
	VERBATIM
)
add_dependencies(${OrbiterCoreTgt} OrbiterVersionInfo)

set_target_properties(${OrbiterCoreTgt}
	PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	COMPILE_DEFINITIONS "NOGRAPHICS;DIRECTINPUT_VERSION=0x0800"
	FOLDER Core
)

set_target_properties(${OrbiterTgt}
	PROPERTIES
	LINK_FLAGS "/SUBSYSTEM:CONSOLE /ENTRY:WinMainCRTStartup"
	RUNTIME_OUTPUT_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	OUTPUT_NAME Orbiter
	VS_DEBUGGER_WORKING_DIRECTORY ${ORBITER_BINARY_ROOT_DIR}
	FOLDER Core
)

target_include_directories(${OrbiterCoreTgt} PUBLIC ${Orbiter_includes} ${TRACY_CLIENT_INCLUDE} ${imgui_SOURCE_DIR}/ ${imgui_SOURCE_DIR}/backends ${implot_SOURCE_DIR}/)

target_link_libraries(${OrbiterCoreTgt} ${Orbiter_common_libs} ${Orbiter_libs} ${TRACY_CLIENT})

add_dependencies(${OrbiterCoreTgt} ${Orbiter_depends})

if(ORBITER_CORE_DLL)
  # Add-on projects link the core's import library as Orbiter.lib, whichever module it names
  set_target_properties(${OrbiterCoreTgt} PROPERTIES ARCHIVE_OUTPUT_NAME Orbiter)
  # The linker writes an import library for an exe as soon as it exports anything. Under its default
  # name that file would replace the core's
  set_target_properties(${OrbiterTgt} PROPERTIES ARCHIVE_OUTPUT_NAME OrbiterLauncher)

  target_include_directories(${OrbiterTgt} PRIVATE ${ORBITER_SOURCE_SDK_INCLUDE_DIR})
  # By file, as the modules do: the target would pass its own libraries on to the launcher
  target_link_libraries(${OrbiterTgt} ${ORBITER_LIB})
  add_dependencies(${OrbiterTgt} ${OrbiterCoreTgt})

  install(TARGETS ${OrbiterCoreTgt} RUNTIME DESTINATION ${ORBITER_INSTALL_ROOT_DIR})
else()
  set_target_properties(${OrbiterTgt} PROPERTIES ENABLE_EXPORTS 1)
endif()

# Installation: Orbiter executable (graphics-server versions)
install(TARGETS ${OrbiterTgt} RUNTIME DESTINATION ${ORBITER_INSTALL_ROOT_DIR})
install(FILES ${ORBITER_LIB} DESTINATION ${ORBITER_INSTALL_SDK_DIR}/lib)

# Copy library to its Orbitersdk/lib location so that external project integrated into the build can find it
add_custom_command(TARGET ${OrbiterCoreTgt} POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory ${ORBITER_BINARY_SDK_DIR}/lib
	COMMAND ${CMAKE_COMMAND} -E copy ${ORBITER_LIB} ${ORBITER_BINARY_SDK_DIR}/lib/ 
)

configure_file(about.hpp.in about.hpp @ONLY)
