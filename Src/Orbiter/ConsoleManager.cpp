#include "ConsoleManager.h"

#include <windows.h>

bool ConsoleManager::IsConsoleExclusive(void) {
    DWORD pids[2];
    DWORD num_pids = GetConsoleProcessList(pids, 2);
    return num_pids <= 1;
}

void ConsoleManager::ShowConsole(bool show)
{
	// An inherited console belongs to the parent process, which may keep it hidden
	// on purpose. Orbiter must not show it, as nothing would hide it again.
	if (!IsConsoleExclusive())
		return;

	HWND wnd = GetConsoleWindow();
	if (wnd) {
		// Without activation, so that the console doesn't take focus from whatever
		// the user is working in while Orbiter runs.
		ShowWindow(wnd, show ? SW_SHOWNOACTIVATE : SW_HIDE);
	}
}
