#pragma once

class ConsoleManager {
public:
    static bool IsConsoleExclusive(void);
    // Show or hide the console window. Does nothing unless Orbiter owns the console
    static void ShowConsole(bool show);
};
