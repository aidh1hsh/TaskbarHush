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

constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT_PTR guardTimer = 1;
constexpr UINT_PTR appearanceTimer = 2;
constexpr UINT_PTR trayTimer = 3;
constexpr UINT guardIntervalMs = 250;
constexpr UINT displaySettleMs = 750;
constexpr UINT trayRetryMs = 2000;
constexpr unsigned maxTrayRetries = 10;
unsigned trayRetriesLeft = 0;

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

HICON trayIcon() {
    // Shared icons are cached and owned by Windows.
    return (HICON)LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(paused ? 2 : 1), IMAGE_ICON,
                            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
}

void registerTray(DWORD operation = NIM_ADD, unsigned retriesLeft = maxTrayRetries) {
    if (trayRetriesLeft)
        KillTimer(owner, trayTimer);
    trayRetriesLeft = 0;
    icon.hIcon = trayIcon();
    // Explorer may have lost the icon or already added it before a timeout.
    const DWORD fallback = operation == NIM_ADD ? NIM_MODIFY : NIM_ADD;
    if (icon.hIcon && (Shell_NotifyIcon(operation, &icon) || Shell_NotifyIcon(fallback, &icon)))
        return;
    if (retriesLeft && SetTimer(owner, trayTimer, trayRetryMs, nullptr))
        trayRetriesLeft = retriesLeft;
}

enum MenuCommand { ToggleGuard = 1, ExitApp, ToggleStartup, ToggleTransparency, DisableTransparency };

const wchar_t *transparencyLabel(appearance::State status) {
    using appearance::State;
    switch (status) {
    case State::Pending: return ui::text(ui::pending);
    case State::Requested: return ui::text(ui::requested);
    case State::Failed: return ui::text(ui::failed);
    default: return ui::text(ui::transparency);
    }
}

void showTrayMenu(HWND h) {
    POINT p;
    GetCursorPos(&p);
    const auto startup = startupState();
    HMENU menu = CreatePopupMenu();
    AppendMenu(menu, MF_STRING, ToggleGuard, paused ? ui::text(ui::resume) : ui::text(ui::pause));
    using appearance::State;
    const auto status = appearance::state();
    AppendMenu(menu, MF_STRING, ToggleTransparency, transparencyLabel(status));
    if (status == State::Failed)
        AppendMenu(menu, MF_STRING, DisableTransparency, ui::text(ui::disableTransparency));
    AppendMenu(menu, MF_STRING | (startup == StartupState::Enabled ? MF_CHECKED : 0), ToggleStartup,
               startup == StartupState::PathChanged ? ui::text(ui::moveStartup) : ui::text(ui::startup));
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenu(menu, MF_STRING, ExitApp, ui::text(ui::exitApp));
    SetForegroundWindow(h);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr);
    DestroyMenu(menu);
    PostMessage(h, WM_NULL, 0, 0);
    switch (cmd) {
    case ToggleGuard:
        if (!updateGuard(!paused))
            warning(ui::text(ui::resumeError));
        registerTray(NIM_MODIFY);
        if (!WritePrivateProfileString(L"TaskbarHush", L"Paused", paused ? L"1" : L"0", ini))
            warning(ui::text(ui::guardSaveError));
        break;
    case ExitApp:
        DestroyWindow(h);
        break;
    case ToggleStartup:
        if (!toggleStartup())
            warning(ui::text(ui::startupError));
        break;
    case DisableTransparency:
        appearance::request(false);
        break;
    case ToggleTransparency: {
        const bool turnOn = status == State::Off || status == State::Failed;
        if (turnOn &&
            MessageBoxExW(h, ui::text(ui::confirm), L"TaskbarHush",
                          MB_YESNO | MB_DEFBUTTON2 | MB_ICONINFORMATION, ui::dialogLanguage()) != IDYES)
            return;
        appearance::request(turnOn);
        break;
    }
    }
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == restart && restart) {
        if (!paused)
            refresh();
        registerTray();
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
        if (wp == trayTimer && trayRetriesLeft)
            registerTray(NIM_ADD, trayRetriesLeft - 1);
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
        appearance::requestStop();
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
    lstrcpy(icon.szTip, L"TaskbarHush");
    registerTray();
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
