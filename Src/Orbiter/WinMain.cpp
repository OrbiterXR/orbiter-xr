// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

// This file is linked into the module that exports OrbiterMain, so it must not import it
#define OAPI_IMPLEMENTATION

#include <windows.h>
#include "OrbiterMain.h"

int WINAPI WinMain (HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR strCmdLine, int nCmdShow)
{
	return OrbiterMain (hInstance, hPrevInstance, strCmdLine, nCmdShow);
}
