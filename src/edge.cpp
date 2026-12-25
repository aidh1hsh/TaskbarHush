#include "taskbarhush.h"
#include <vector>
#include <algorithm>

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

// A topmost taskbar can move ahead of a topmost shield without changing size.
// Check the exposed strip and leave windows above the taskbar in place.
void repairOrder(HWND bar, HWND shield, const RECT &strip) {
    if (!(GetWindowLongPtr(bar, GWL_EXSTYLE) & WS_EX_TOPMOST))
        return;
    const LONG width = strip.right - strip.left;
    for (int i : {1, 3, 5}) {
        POINT point{strip.left + width * i / 6, strip.bottom - 1};
        HWND hit = WindowFromPoint(point);
        if (hit != bar && GetAncestor(hit, GA_ROOT) != bar)
            continue;
        HWND above = GetWindow(bar, GW_HWNDPREV);
        if (above == shield)
            return;
        if (above && !(GetWindowLongPtr(above, GWL_EXSTYLE) & WS_EX_TOPMOST))
            return;
        SetWindowPos(shield, above ? above : HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOMOVE | SWP_NOSIZE);
        return;
    }
}

BOOL CALLBACK scan(HWND h, LPARAM) {
    wchar_t cls[64];
    GetClassName(h, cls, 64);
    if (lstrcmp(cls, L"Shell_TrayWnd") && lstrcmp(cls, L"Shell_SecondaryTrayWnd"))
        return TRUE;
    RECT b{};
    MONITORINFO mi{sizeof(mi)};
    if (!IsWindowVisible(h) || !GetWindowRect(h, &b) ||
        !GetMonitorInfo(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi))
        return TRUE;
    RECT m = mi.rcMonitor;
    if (!hidden(b, m))
        return TRUE;
    int y = std::min(b.top, m.bottom - 1);
    auto it = std::find_if(guards.begin(), guards.end(), [h](Guard g) { return g.bar == h; });
    if (it == guards.end()) {
        HWND w =
            CreateWindowEx(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TOPMOST,
                           L"STATIC", L"TaskbarHushEdge", WS_POPUP, m.left, y, m.right - m.left,
                           m.bottom - y, owner, nullptr, GetModuleHandle(nullptr), nullptr);
        if (!w)
            return TRUE;
        SetLayeredWindowAttributes(w, 0, 1, LWA_ALPHA);
        guards.push_back({h, w, true});
        it = guards.end() - 1;
    }
    it->seen = true;
    RECT r{}, strip{m.left, y, m.right, m.bottom};
    if (!IsWindowVisible(it->shield) || !GetWindowRect(it->shield, &r) || !EqualRect(&r, &strip))
        SetWindowPos(it->shield, nullptr, m.left, y, m.right - m.left, m.bottom - y,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOZORDER);
    repairOrder(h, it->shield, strip);
    return TRUE;
}

void refresh() {
    for (auto &g : guards)
        g.seen = false;
    APPBARDATA data{sizeof(data)};
    if (!paused && (SHAppBarMessage(ABM_GETSTATE, &data) & ABS_AUTOHIDE))
        EnumWindows(scan, 0);
    for (auto i = guards.begin(); i != guards.end();) {
        if (!i->seen) {
            DestroyWindow(i->shield);
            i = guards.erase(i);
        } else
            ++i;
    }
}
