#include "taskbarhush.h"
#include <shlobj.h>
#include <strsafe.h>
wchar_t ini[MAX_PATH], command[MAX_PATH + 4];
constexpr auto runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

StartupState startupState() {
    wchar_t value[MAX_PATH + 4]{};
    DWORD size = sizeof(value);
    auto e = RegGetValue(HKEY_CURRENT_USER, runKey, L"TaskbarHush", RRF_RT_REG_SZ, nullptr, value,
                         &size);
    if (e == ERROR_FILE_NOT_FOUND)
        return StartupState::Disabled;
    if (e != ERROR_SUCCESS)
        return StartupState::Error;
    if (!lstrcmpi(value, command))
        return StartupState::Enabled;
    const wchar_t *leaf = wcsrchr(value, L'\\');
    return value[0] == L'"' && leaf && !lstrcmpi(leaf + 1, L"TaskbarHush.exe\"")
               ? StartupState::PathChanged
               : StartupState::Error;
}

bool saveStartup(bool on) {
    return WritePrivateProfileString(L"TaskbarHush", L"AutoStart", on ? L"1" : L"0", ini);
}

bool toggleStartup() {
    const auto state = startupState();
    if (state == StartupState::Error)
        return false;
    // An explicit path switch replaces the old entry with this executable.
    const bool enabled = state == StartupState::Enabled;
    if (!saveStartup(!enabled))
        return false;
    auto e = enabled ? RegDeleteKeyValue(HKEY_CURRENT_USER, runKey, L"TaskbarHush")
                     : RegSetKeyValue(HKEY_CURRENT_USER, runKey, L"TaskbarHush", REG_SZ, command,
                                      (lstrlen(command) + 1) * sizeof(wchar_t));
    if (e == ERROR_SUCCESS)
        return true;
    saveStartup(enabled);
    return false;
}

bool initSettings() {
    wchar_t path[MAX_PATH];
    DWORD len = GetModuleFileName(nullptr, path, MAX_PATH);
    if (!len || len >= MAX_PATH)
        return false;
    StringCchPrintf(command, MAX_PATH + 4, L"\"%s\"", path);
    if (FAILED(SHGetFolderPath(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, ini)) ||
        FAILED(StringCchCat(ini, MAX_PATH, L"\\TaskbarHush")))
        return false;
    if (!CreateDirectory(ini, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    if (lstrlen(ini) + 24 >= MAX_PATH)
        return false;
    StringCchCat(ini, MAX_PATH, L"\\TaskbarHush.ini");
    // Appearance is opt-in. Never import a previous tool's transparency setting.
    if (GetFileAttributes(ini) == INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileString(L"TaskbarHush", L"Paused", L"0", ini);
        WritePrivateProfileString(L"TaskbarHush", L"Transparent", L"0", ini);
    }
    paused = GetPrivateProfileInt(L"TaskbarHush", L"Paused", 0, ini) != 0;
    return true;
}

void syncStartup() {
    const auto state = startupState();
    if (state == StartupState::Error)
        return;
    const bool enabled = state == StartupState::Enabled;
    if (GetPrivateProfileInt(L"TaskbarHush", L"AutoStart", 2, ini) != unsigned(enabled))
        saveStartup(enabled);
}
