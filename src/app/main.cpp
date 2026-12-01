#include "app/main_window.hpp"

#include <windows.h>

// Purpose: Enter the native Windows GUI process.
// Supply the complete Windows command line, including the executable, for standard Shell32 argument parsing.
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    flitzzip::app::MainWindow window;
    return window.run(instance, show_command, GetCommandLineW());
}
