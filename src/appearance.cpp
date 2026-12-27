#include "taskbarhush.h"
#include <atomic>
#include <strsafe.h>
#include "ui_text.h"
#include <wincrypt.h>

namespace appearance {

// TranslucentTB 2026.4, ExplorerTAP/ITaskbarAppearanceService.idl (GPL-3.0).
// External linkage is required for the COM implementation supplied by the DLL.
struct Service : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarAppearance(HWND, int, UINT) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarBlur(HWND, UINT, float) = 0;
    virtual HRESULT STDMETHODCALLTYPE ReturnTaskbarToDefaultAppearance(HWND) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarBorderVisibility(HWND, BOOL) = 0;
    virtual HRESULT STDMETHODCALLTYPE RestoreAllTaskbarsToDefault() = 0;
    virtual HRESULT STDMETHODCALLTYPE RestoreAllTaskbarsToDefaultWhenProcessDies(DWORD) = 0;
};

namespace {
constexpr DWORD componentBytes = 575920;
// A cold shell may expose Shell_TrayWnd well before XAML is ready.
constexpr DWORD retryDelaysMs[] = {0, 750, 1500, 3000, 5000, 8000};
constexpr ULONGLONG retryBudgetMs = 20000;
constexpr ULONGLONG warningCooldownMs = 60000;
ULONGLONG lastWarning = 0;
HANDLE wake = nullptr, worker = nullptr;
std::atomic<unsigned> generation{0};
std::atomic<bool> stopping{false};
State uiState = State::Off;
HWND connectedBar = nullptr;
DWORD connectedPid = 0;

// Local, bounded failure history. No window titles, usernames or network access.
void logFailure(const char *stage, HRESULT error) {
    wchar_t path[MAX_PATH];
    if (FAILED(StringCchCopy(path, MAX_PATH, ini))) return;
    auto leaf = wcsrchr(path, L'\\');
    if (!leaf || FAILED(StringCchCopy(leaf + 1, MAX_PATH - (leaf + 1 - path), L"appearance.log")))
        return;
    HANDLE file = CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    if (GetFileSize(file, nullptr) >= 16384)
        SetEndOfFile(file);
    else
        SetFilePointer(file, 0, nullptr, FILE_END);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char line[160];
    HRESULT formatted = StringCchPrintfA(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u %s 0x%08lX\r\n",
                         now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
                         stage, static_cast<unsigned long>(error));
    DWORD written;
    if (SUCCEEDED(formatted)) WriteFile(file, line, lstrlenA(line), &written, nullptr);
    CloseHandle(file);
}
constexpr GUID iid = {0x5bcf9150, 0xc28a, 0x4ef2, {0x91, 0x3c, 0x4c, 0x3e, 0xa2, 0xf5, 0xea, 0xd0}};
Service *service = nullptr;
HMODULE module = nullptr;

// Pin the signed x64 component. Keep the file locked during loading.
HMODULE loadComponent() {
    wchar_t path[MAX_PATH];
    lstrcpy(path, ini);
    auto file = wcsrchr(path, L'\\') + 1;
    if (file - path + 17 > MAX_PATH)
        return nullptr;
    lstrcpy(file, L"ExplorerTAP.dll");
    auto resource = FindResource(nullptr, MAKEINTRESOURCE(101), RT_RCDATA);
    if (!resource || SizeofResource(nullptr, resource) != componentBytes)
        return nullptr;
    auto data = LockResource(LoadResource(nullptr, resource));
    if (!data)
        return nullptr;
    // Publish atomically. Never rewrite a matching DLL already in use by Explorer.
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    bool same = false;
    if (f != INVALID_HANDLE_VALUE) {
        if (GetFileSize(f, nullptr) == componentBytes) {
            HANDLE m = CreateFileMapping(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
            if (m) {
                auto view = MapViewOfFile(m, FILE_MAP_READ, 0, 0, componentBytes);
                if (view) {
                    same = !memcmp(view, data, componentBytes);
                    UnmapViewOfFile(view);
                }
                CloseHandle(m);
            }
        }
        CloseHandle(f);
    }
    if (!same) {
        wchar_t tmp[MAX_PATH];
        lstrcpy(tmp, path);
        lstrcat(tmp, L".tmp");
        HANDLE out = CreateFile(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE)
            return nullptr;
        DWORD written = 0;
        bool ok =
            WriteFile(out, data, componentBytes, &written, nullptr) && written == componentBytes;
        CloseHandle(out);
        if (!ok || !MoveFileEx(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
            DeleteFile(tmp);
            return nullptr;
        }
    }
    f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return nullptr;
    constexpr BYTE expected[] = {0xee, 0x40, 0x51, 0xd9, 0xe1, 0x80, 0x5d, 0xc9, 0xb9, 0x40, 0xca,
                                 0xa7, 0x78, 0x16, 0x42, 0x3f, 0x9c, 0xba, 0x31, 0xa9, 0xf9, 0xb5,
                                 0xea, 0x51, 0xdb, 0x84, 0x04, 0x05, 0xd3, 0x65, 0xd1, 0x9c};
    HMODULE loaded = nullptr;
    if (GetFileSize(f, nullptr) == componentBytes) {
        HANDLE map = CreateFileMapping(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (map) {
            auto bytes = (const BYTE *)MapViewOfFile(map, FILE_MAP_READ, 0, 0, componentBytes);
            BYTE digest[32];
            DWORD count = sizeof(digest);
            if (bytes) {
                if (CryptHashCertificate2(L"SHA256", 0, nullptr, bytes, componentBytes, digest,
                                          &count) &&
                    !memcmp(expected, digest, sizeof(expected)))
                    loaded = LoadLibraryEx(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                UnmapViewOfFile(bytes);
            }
            CloseHandle(map);
        }
    }
    CloseHandle(f);
    return loaded;
}

bool disconnect();

bool connectService() {
    HWND primary = FindWindow(L"Shell_TrayWnd", nullptr);
    DWORD pid = 0;
    if (!primary || !GetWindowThreadProcessId(primary, &pid)) {
        logFailure("taskbar-not-ready", HRESULT_FROM_WIN32(ERROR_NOT_READY));
        return false;
    }
    if (service && connectedBar == primary && connectedPid == pid)
        return true;
    if (service)
        disconnect();
    if (stopping)
        return false;
    if (!module)
        module = loadComponent();
    if (stopping)
        return false;
    if (!module) {
        logFailure("component-load-or-validation", E_FAIL);
        return false;
    }
    using Connect = HRESULT (*)(HWND, REFIID, void **);
    auto connect = reinterpret_cast<Connect>(GetProcAddress(module, "InjectExplorerTAP"));
    Service *candidate = nullptr;
    HRESULT hr = connect ? connect(primary, iid, (void **)&candidate) : E_NOINTERFACE;
    if (FAILED(hr) || !candidate) {
        logFailure("connect", FAILED(hr) ? hr : E_POINTER);
        return false;
    }
    // No appearance changes have been made on this connection yet.
    if (stopping) {
        candidate->Release();
        return false;
    }
    hr = candidate->RestoreAllTaskbarsToDefaultWhenProcessDies(GetCurrentProcessId());
    if (FAILED(hr)) {
        logFailure("register-restore", hr);
        candidate->Release();
        return false;
    }
    connectedBar = primary;
    connectedPid = pid;
    service = candidate;
    return true;
}

// Only the worker touches the module and COM interfaces.
bool disconnect() {
    if (!service)
        return true;
    HRESULT hr = service->RestoreAllTaskbarsToDefault();
    service->Release();
    service = nullptr;
    return SUCCEEDED(hr);
}

bool applyToBar(HWND bar, bool primary) {
    if (stopping)
        return false;
    constexpr int solidColor = 1;
    HRESULT hr = service->SetTaskbarAppearance(bar, solidColor, 0);
    if (hr != S_OK) {
        logFailure(primary ? "background" : "secondary-background", hr);
        return false;
    }
    if (stopping)
        return false;
    hr = service->SetTaskbarBorderVisibility(bar, FALSE);
    if (hr != S_OK) {
        logFailure(primary ? "border" : "secondary-border", hr);
        return false;
    }
    return true;
}

bool primaryStillCurrent() {
    DWORD pid = 0;
    return connectedBar == FindWindow(L"Shell_TrayWnd", nullptr) &&
           GetWindowThreadProcessId(connectedBar, &pid) && pid == connectedPid;
}

bool applyToTaskbars() {
    // Use the same HWND that established the service. During logon a separate
    // top-level window enumeration can miss an already connected taskbar.
    if (!primaryStillCurrent()) {
        logFailure("primary-changed", HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE));
        return false;
    }
    if (!applyToBar(connectedBar, true))
        return false;

    // A secondary taskbar disappearing must not undo the primary's appearance.
    HWND secondary = nullptr;
    while (!stopping &&
           (secondary = FindWindowEx(nullptr, secondary, L"Shell_SecondaryTrayWnd", nullptr))) {
        DWORD pid = 0;
        if (GetWindowThreadProcessId(secondary, &pid) && pid == connectedPid)
            applyToBar(secondary, false);
    }
    if (!primaryStillCurrent()) {
        logFailure("primary-replaced", HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE));
        return false;
    }
    return true;
}

enum Result { Applied, Failed, RestoreFailed };

DWORD WINAPI run(void *) {
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(wake, INFINITE);
        if (stopping)
            break;
        const unsigned id = generation.load();
        if (!(id & 1)) {
            if (!disconnect())
                PostMessage(owner, resultMessage, id, RestoreFailed);
            continue;
        }
        bool ok = false;
        // Retry transient failures, but never stack multiple long ExplorerTAP timeouts.
        const auto started = GetTickCount64();
        if (FAILED(com))
            logFailure("COM", com);
        for (DWORD delay : retryDelaysMs) {
            if (FAILED(com) || stopping || id != generation ||
                GetTickCount64() - started + delay > retryBudgetMs)
                break;
            if (delay && WaitForSingleObject(wake, delay) != WAIT_TIMEOUT) {
                SetEvent(wake);
                break;
            }
            if (stopping || id != generation)
                break;
            ok = false;
            if (connectService() && id == generation && !stopping)
                ok = applyToTaskbars();
            // Reapply once after a first-pass success while Explorer settles.
            if (ok && delay > 0)
                break;
            if (!ok)
                disconnect();
        }
        if (stopping)
            break;
        if (id != generation)
            continue;
        PostMessage(owner, resultMessage, id, ok ? Applied : Failed);
    }
    disconnect();
    // DLL detach revokes COM registrations, so unload before COM teardown.
    if (module)
        FreeLibrary(module);
    if (SUCCEEDED(com))
        CoUninitialize();
    return 0;
}

void save(bool on) {
    if (!WritePrivateProfileString(L"TaskbarHush", L"Transparent", on ? L"1" : L"0", ini))
        warning(ui::text(ui::appearanceSaveError));
}
} // namespace

State state() { return uiState; }

void request(bool enable) {
    if (enable && !worker) {
        wake = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (wake)
            worker = CreateThread(nullptr, 0, run, nullptr, 0, nullptr);
        if (!worker) {
            if (wake)
                CloseHandle(wake);
            uiState = State::Failed;
            warning(ui::text(ui::workerError));
            return;
        }
    }
    uiState = enable ? State::Pending : State::Off;
    // Odd generations enable, even generations disable. Ignore stale replies.
    generation = ((generation.load() + 2u) & ~1u) | unsigned(enable);
    if (worker)
        SetEvent(wake);
    if (!enable)
        save(false);
}

void handleResult(WPARAM id, LPARAM result) {
    if (id != generation)
        return;
    if (result == RestoreFailed) {
        warning(ui::text(ui::restoreError));
        return;
    }
    if (uiState != State::Pending)
        return;
    if (result == Applied) {
        uiState = State::Requested;
        if (!GetPrivateProfileInt(L"TaskbarHush", L"Transparent", 0, ini))
            save(true);
    } else {
        uiState = State::Failed;
        const auto now = GetTickCount64();
        if (!lastWarning || now - lastWarning >= warningCooldownMs) {
            lastWarning = now;
            warning(ui::text(ui::applyError));
        }
    }
}

void requestStop() {
    if (worker && !stopping.exchange(true))
        SetEvent(wake);
}

void shutdown() {
    if (!worker)
        return;
    requestStop();
    // The worker owns the service and DLL until restoration and COM cleanup finish.
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    CloseHandle(wake);
    worker = wake = nullptr;
}
} // namespace appearance
