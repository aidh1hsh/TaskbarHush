#include "taskbarhush.h"
#include "ui_text.h"
// Shared with the original app to prevent two edge guards running together.
constexpr wchar_t name[] = L"WinBar.Edge.09B3";
HWND owner;
UINT restart;
bool paused;
NOTIFYICONDATA icon{};

void warning(const wchar_t *message) {
    auto tip = icon;
    tip.uFlags = NIF_INFO;
    tip.dwInfoFlags = NIIF_WARNING;
    lstrcpy(tip.szInfoTitle, L"TaskbarHush");
    lstrcpyn(tip.szInfo, message, 128);
    Shell_NotifyIcon(NIM_MODIFY, &tip);
}

constexpr UINT_PTR guardTimer = 1;
constexpr UINT guardIntervalMs = 250;

bool updateGuard(bool pause) {
    paused = pause;
    if (paused)
        KillTimer(owner, guardTimer);
    refresh(); // Drop shields on pause, rebuild immediately on resume.
    if (!paused && !SetTimer(owner, guardTimer, guardIntervalMs, nullptr)) {
        paused = true;
        refresh();
        return false;
    }
    return true;
}

void tray(DWORD op) {
    lstrcpy(icon.szTip, L"TaskbarHush");
    Shell_NotifyIcon(op, &icon);
}

constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT_PTR appearanceTimer = 2;
constexpr UINT displaySettleMs = 750;

enum MenuCommand { ToggleGuard = 1, ExitApp, ToggleStartup, ToggleTransparency };

void showTrayMenu(HWND h) {
    POINT p;
    GetCursorPos(&p);
    const auto startup = startupState();
    HMENU menu = CreatePopupMenu();
    AppendMenu(menu, MF_STRING, ToggleGuard, paused ? ui::text(ui::resume) : ui::text(ui::pause));
    using appearance::State;
    const auto status = appearance::state();
    const bool turnOn = status == State::Off || status == State::Failed;
    const wchar_t *label = ui::text(ui::transparency);
    if (status == State::Pending)
        label = ui::text(ui::pending);
    if (status == State::Requested)
        label = ui::text(ui::requested);
    if (status == State::Failed)
        label = ui::text(ui::failed);
    AppendMenu(menu, MF_STRING, ToggleTransparency, label);
    AppendMenu(menu, MF_STRING | (startup == StartupState::Enabled ? MF_CHECKED : 0), ToggleStartup,
               startup == StartupState::PathChanged ? ui::text(ui::moveStartup) : ui::text(ui::startup));
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenu(menu, MF_STRING, ExitApp, ui::text(ui::exitApp));
    SetForegroundWindow(h);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr);
    DestroyMenu(menu);
    PostMessage(h, WM_NULL, 0, 0);
    if (cmd == ToggleGuard) {
        if (!updateGuard(!paused))
            warning(ui::text(ui::resumeError));
        if (!WritePrivateProfileString(L"TaskbarHush", L"Paused", paused ? L"1" : L"0", ini))
            warning(ui::text(ui::guardSaveError));
    }
    if (cmd == ExitApp) {
        DestroyWindow(h);
        return;
    }
    if (cmd == ToggleStartup && !toggleStartup())
        warning(ui::text(ui::startupError));
    if (cmd == ToggleTransparency) {
        if (turnOn &&
            MessageBoxExW(h,
                       ui::text(ui::confirm),
                       L"TaskbarHush", MB_YESNO | MB_DEFBUTTON2 | MB_ICONINFORMATION, ui::dialogLanguage()) != IDYES)
            return;
        appearance::request(turnOn);
    }
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == restart && restart) {
        if (!paused)
            refresh();
        tray(NIM_ADD);
        if (appearance::state() != appearance::State::Off)
            appearance::request(true);
        return 0;
    }
    switch (msg) {
    case WM_DISPLAYCHANGE:
    case WM_THEMECHANGED:
        if (appearance::state() == appearance::State::Requested)
            SetTimer(h, appearanceTimer, displaySettleMs, nullptr);
        break;
    case appearance::resultMessage:
        appearance::handleResult(wp, lp);
        return 0;
    case WM_TIMER:
        if (wp == guardTimer && !paused)
            refresh();
        if (wp == appearanceTimer) {
            KillTimer(h, appearanceTimer);
            if (appearance::state() == appearance::State::Requested)
                appearance::request(true);
        }
        return 0;
    case trayMessage:
        if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP) {
            showTrayMenu(h);
        }
        return 0;
    case WM_DESTROY:
        Shell_NotifyIcon(NIM_DELETE, &icon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR args, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!lstrcmpA(args, "--stop")) {
        HWND h = FindWindow(name, nullptr);
        if (h)
            PostMessage(h, WM_CLOSE, 0, 0);
        return 0;
    }
    if (!CreateMutex(nullptr, FALSE, name) || GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    if (!initSettings())
        return 1;
    WNDCLASS wc{};
    wc.lpfnWndProc = proc;
    wc.lpszClassName = name;
    wc.hInstance = inst;
    RegisterClass(&wc);
    restart = RegisterWindowMessage(L"TaskbarCreated");
    owner = CreateWindow(name, name, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!owner)
        return 1;
    // Protect the edge first, even if Explorer is slow to register tray icons.
    const bool guardReady = updateGuard(paused);
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    icon.cbSize = sizeof(icon);
    icon.hWnd = owner;
    icon.uID = 1;
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    icon.uCallbackMessage = trayMessage;
    icon.hIcon =
        (HICON)LoadImage(inst, MAKEINTRESOURCE(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                         GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    tray(NIM_ADD);
    if (!guardReady)
        warning(ui::text(ui::timerError));
    syncStartup();
    if (GetPrivateProfileInt(L"TaskbarHush", L"Transparent", 0, ini))
        appearance::request(true);
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    appearance::shutdown();
    if (SUCCEEDED(com))
        CoUninitialize();
    return 0;
}
