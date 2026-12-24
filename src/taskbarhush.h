#pragma once
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
extern HWND owner;
extern bool paused;
extern wchar_t ini[MAX_PATH];
bool initSettings();
bool toggleStartup();
int startup();
void refresh();
namespace appearance {
    bool enable();
    void disable();
    void apply();
    bool active();
}
