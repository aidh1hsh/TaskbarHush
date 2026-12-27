#pragma once
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
extern HWND owner;
extern bool paused;
extern wchar_t ini[MAX_PATH];
bool initSettings();
void syncStartup();
bool toggleStartup();
enum class StartupState { Disabled, Enabled, PathChanged, Error };
StartupState startupState();
void refresh();

namespace appearance {
constexpr UINT resultMessage = WM_APP + 2;
enum class State { Off, Pending, Requested, Failed };
State state();
void request(bool enable);
void handleResult(WPARAM id, LPARAM result);
void requestStop();
void shutdown();
} // namespace appearance

void warning(const wchar_t *message);
