#include <exception>
#include <filesystem>
#include <iostream>
#include "Game.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// Always run from the folder that contains the .exe, so "assets/" and "controls.cfg"
// are found no matter how the game was started (shortcut, double-click, another folder...).
static void useExeFolderAsWorkingDir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        std::error_code ec;
        std::filesystem::current_path(std::filesystem::path(buf).parent_path(), ec);
    }
#endif
}

int main() {
    useExeFolderAsWorkingDir();
    try {
        Game game;
        game.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
#ifdef _WIN32
        MessageBoxA(nullptr, e.what(), "KUROKEN - error", MB_OK | MB_ICONERROR);
#endif
        return 1;
    }
    return 0;
}
