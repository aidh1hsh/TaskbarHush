#include "taskbarhush.h"
#include <vector>
#include <algorithm>

namespace {
struct Guard {
    HWND bar, shield;
    bool seen;
};

std::vector<Guard> guards;
constexpr int maxEdgeHeight = 8;
constexpr int minTaskbarHeight = 12;

bool hidden(RECT b, RECT m) {
    return b.bottom > m.bottom && b.top >= m.bottom - maxEdgeHeight && b.top <= m.bottom &&
           b.bottom - b.top > minTaskbarHeight;
}

// Window frames can extend past the monitor even for ordinary maximized apps.
bool foregroundCovers(const RECT &monitor) {
    HWND w = GetForegroundWindow();
    if (!w || w == GetShellWindow() || w == GetDesktopWindow() || !IsWindowVisible(w) || IsIconic(w))
        return false;
    wchar_t cls[64];
    if (!GetClassName(w, cls, 64) || !lstrcmp(cls, L"WorkerW") || !lstrcmp(cls, L"Progman"))
        return false;
    RECT client{};
    if (!GetClientRect(w, &client))
        return false;
    // A zero offset is valid for a fullscreen window at the desktop origin.
    SetLastError(ERROR_SUCCESS);
    if (!MapWindowPoints(w, nullptr, reinterpret_cast<POINT *>(&client), 2) && GetLastError())
        return false;
    return client.left <= monitor.left && client.top <= monitor.top &&
           client.right >= monitor.right && client.bottom >= monitor.bottom;
}

// A topmost taskbar can move ahead of a topmost shield without changing size.
// Check the exposed strip and leave windows above the taskbar in place.
bool repairOrder(HWND bar, HWND shield, const RECT &strip) {
    const LONG width = strip.right - strip.left;
    for (int i : {1, 3, 5}) {
        POINT point{strip.left + width * i / 6, strip.bottom - 1};
        HWND hit = WindowFromPoint(point);
        if (hit != bar && GetAncestor(hit, GA_ROOT) != bar)
            continue;
        HWND above = GetWindow(bar, GW_HWNDPREV);
        if (above == shield)
            return true;
        if (above && !(GetWindowLongPtr(above, GWL_EXSTYLE) & WS_EX_TOPMOST))
            return true;
        return SetWindowPos(shield, above ? above : HWND_TOPMOST, 0, 0, 0, 0,
                            SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOMOVE | SWP_NOSIZE);
    }
    return true;
}

void updateTaskbar(HWND h) {
    RECT b{};
    if (!IsWindowVisible(h) || !GetWindowRect(h, &b))
        return;
    // A hidden taskbar can extend onto the monitor below. Probe the row just above it.
    const RECT anchor{b.left, b.top - 1, b.right, b.top};
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfo(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &mi))
        return;
    RECT m = mi.rcMonitor;
    if (!hidden(b, m))
        return;
    const bool topmost = (GetWindowLongPtr(h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    // Yield only on the covered monitor when Explorer has lowered its taskbar.
    if (!topmost && foregroundCovers(m))
        return;
    const RECT strip{m.left, std::min(b.top, m.bottom - 1), m.right, m.bottom};
    const int width = strip.right - strip.left;
    const int height = strip.bottom - strip.top;
    auto it = std::find_if(guards.begin(), guards.end(), [h](const Guard &g) { return g.bar == h; });
    if (it == guards.end()) {
        HWND w =
            CreateWindowEx(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TOPMOST,
                           L"STATIC", L"TaskbarHushEdge", WS_POPUP, strip.left, strip.top,
                           width, height, owner, nullptr, GetModuleHandle(nullptr), nullptr);
        if (!w)
            return;
        if (!SetLayeredWindowAttributes(w, 0, 1, LWA_ALPHA)) {
            DestroyWindow(w);
            return;
        }
        guards.push_back({h, w, false});
        it = guards.end() - 1;
    }
    // Leave failed shields unseen so refresh() removes them before the next scan.
    RECT r{};
    if (!IsWindowVisible(it->shield) || !GetWindowRect(it->shield, &r) || !EqualRect(&r, &strip)) {
        if (!SetWindowPos(it->shield, nullptr, strip.left, strip.top, width, height,
                          SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOZORDER))
            return;
    }
    it->seen = !topmost || repairOrder(h, it->shield, strip);
}
} // namespace

void refresh() {
    for (auto &g : guards)
        g.seen = false;
    APPBARDATA data{sizeof(data)};
    if (!paused && (SHAppBarMessage(ABM_GETSTATE, &data) & ABS_AUTOHIDE)) {
        if (HWND primary = FindWindow(L"Shell_TrayWnd", nullptr))
            updateTaskbar(primary);
        HWND secondary = nullptr;
        while ((secondary = FindWindowEx(nullptr, secondary, L"Shell_SecondaryTrayWnd", nullptr)))
            updateTaskbar(secondary);
    }
    for (auto i = guards.begin(); i != guards.end();) {
        if (!i->seen) {
            DestroyWindow(i->shield);
            i = guards.erase(i);
        } else
            ++i;
    }
}
