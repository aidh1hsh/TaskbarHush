#include <atomic>
#include "taskbarhush.h"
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
constexpr DWORD retryDelayMs = 750;
constexpr int maxAttempts = 3;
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
    HMODULE module = nullptr;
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
                    module = LoadLibraryEx(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                UnmapViewOfFile(bytes);
            }
            CloseHandle(map);
        }
    }
    CloseHandle(f);
    return module;
}

bool connectService() {
    if (service)
        return true;
    HWND primary = FindWindow(L"Shell_TrayWnd", nullptr);
    if (!primary)
        return false;
    if (!module)
        module = loadComponent();
    if (!module)
        return false;
    using Connect = HRESULT (*)(HWND, REFIID, void **);
    auto connect = reinterpret_cast<Connect>(GetProcAddress(module, "InjectExplorerTAP"));
    Service *candidate = nullptr;
    if (!connect || FAILED(connect(primary, iid, (void **)&candidate)) || !candidate)
        return false;
    if (FAILED(candidate->RestoreAllTaskbarsToDefaultWhenProcessDies(GetCurrentProcessId()))) {
        candidate->Release();
        return false;
    }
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

struct ApplyResult {
    bool primary = false;
    bool ok = true;
};

BOOL CALLBACK clearBar(HWND h, LPARAM param) {
    auto &result = *reinterpret_cast<ApplyResult *>(param);
    wchar_t cls[64]{};
    GetClassName(h, cls, 64);
    if (!lstrcmp(cls, L"Shell_TrayWnd"))
        result.primary = true;
    else if (lstrcmp(cls, L"Shell_SecondaryTrayWnd"))
        return TRUE;
    constexpr int solidColor = 1;
    if (service->SetTaskbarAppearance(h, solidColor, 0) != S_OK ||
        service->SetTaskbarBorderVisibility(h, FALSE) != S_OK)
        result.ok = false;
    return TRUE;
}

HANDLE wake = nullptr, worker = nullptr;
std::atomic<unsigned> generation{0};
std::atomic<bool> stopping{false};
State uiState = State::Off;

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
        // Explorer can return S_OK before its XAML background is ready.
        // Reapply after startup, with one additional retry for errors.
        for (int attempt = 0; attempt < maxAttempts && id == generation && !stopping; ++attempt) {
            if (attempt && WaitForSingleObject(wake, retryDelayMs) != WAIT_TIMEOUT) {
                SetEvent(wake);
                break;
            }
            ok = false;
            if (SUCCEEDED(com) && connectService() && id == generation && !stopping) {
                ApplyResult result;
                ok = EnumWindows(clearBar, reinterpret_cast<LPARAM>(&result)) && result.primary &&
                     result.ok;
            }
            if (ok && attempt > 0)
                break;
            if (!ok)
                disconnect();
        }
        if (stopping)
            break;
        if (id != generation)
            continue;
        if (!ok)
            disconnect();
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
        warning(L"无法保存透明设置，请检查用户配置目录写入权限。");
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
            warning(L"无法启动透明功能，鼠标拦截不受影响。");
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
        warning(L"任务栏背景恢复失败，请检查资源管理器。");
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
        warning(L"无法应用任务栏透明，可在托盘菜单重试。鼠标拦截不受影响。");
    }
}

void shutdown() {
    if (!worker)
        return;
    stopping = true;
    SetEvent(wake);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    CloseHandle(wake);
}
} // namespace appearance
