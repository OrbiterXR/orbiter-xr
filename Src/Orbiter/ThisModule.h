// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#ifndef ORBITER_THIS_MODULE_H
#define ORBITER_THIS_MODULE_H

#include <windows.h>

// Placed by the linker at the load address of every image it produces
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace orbiter {
	// Handle of the exe or DLL this code is linked into. The core's resources and window classes
	// belong to that module, which GetModuleHandle(NULL) names only while the core is the exe.
	inline HINSTANCE ThisModule () { return reinterpret_cast<HINSTANCE>(&__ImageBase); }
}

#endif // ORBITER_THIS_MODULE_H
