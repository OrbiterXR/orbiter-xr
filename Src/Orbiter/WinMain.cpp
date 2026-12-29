// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

// Enable visual styles. Source: https://msdn.microsoft.com/en-us/library/windows/desktop/bb773175(v=vs.85).aspx
// Only the manifest of the exe selects the common controls version for the whole process
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include <windows.h>
#include "OrbiterMain.h"

int WINAPI WinMain (HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR strCmdLine, int nCmdShow)
{
	return OrbiterMain (hInstance, hPrevInstance, strCmdLine, nCmdShow);
}
