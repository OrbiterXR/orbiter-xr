// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#include <windows.h>

// The core links Orbitersdk.lib for Dear ImGui, and that library also contains the DllMain of add-ons,
// which registers a module with the core. Without a definition here, only the order in which the
// linker searches the libraries keeps that one out of OrbiterCore.dll.
BOOL WINAPI DllMain (HINSTANCE, DWORD, LPVOID)
{
	return TRUE;
}
