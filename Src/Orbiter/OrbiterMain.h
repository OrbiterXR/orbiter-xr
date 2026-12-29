// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#ifndef ORBITER_MAIN_H
#define ORBITER_MAIN_H

#include "OrbiterAPI.h"

// Runs the application and returns the process exit code. Takes the arguments of WinMain unchanged.
// hInstance is the module of the caller: the core must not look up its own resources or window
// classes with it (see ThisModule.h).
OAPIFUNC int OrbiterMain (HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR strCmdLine, int nCmdShow);

#endif // ORBITER_MAIN_H
