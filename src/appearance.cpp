#include "taskbarhush.h"
#include <wincrypt.h>

namespace appearance {

// TranslucentTB 2026.4, ExplorerTAP/ITaskbarAppearanceService.idl (GPL-3.0).
// External linkage is required for the COM implementation supplied by the DLL.
struct Service : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarAppearance(HWND,int,UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarBlur(HWND,UINT,float)=0;
    virtual HRESULT STDMETHODCALLTYPE ReturnTaskbarToDefaultAppearance(HWND)=0;
    virtual HRESULT STDMETHODCALLTYPE SetTaskbarBorderVisibility(HWND,BOOL)=0;
    virtual HRESULT STDMETHODCALLTYPE RestoreAllTaskbarsToDefault()=0;
    virtual HRESULT STDMETHODCALLTYPE RestoreAllTaskbarsToDefaultWhenProcessDies(DWORD)=0;
};
namespace {
constexpr GUID iid={0x5bcf9150,0xc28a,0x4ef2,{0x91,0x3c,0x4c,0x3e,0xa2,0xf5,0xea,0xd0}};
Service* service=nullptr;

// Pin the signed x64 component. Keep the file locked during loading.
HMODULE loadComponent(){
    wchar_t path[MAX_PATH];
    lstrcpy(path,ini);
    auto file=wcsrchr(path,L'\\')+1;
    if(file-path+17>MAX_PATH)return nullptr;
    lstrcpy(file,L"ExplorerTAP.dll");
    auto resource=FindResource(nullptr,MAKEINTRESOURCE(101),RT_RCDATA);
    if(!resource || SizeofResource(nullptr,resource)!=575920)return nullptr;
    auto data=LockResource(LoadResource(nullptr,resource));
    if(!data)return nullptr;
    // Publish atomically. Never rewrite a matching DLL already in use by Explorer.
    HANDLE f=CreateFile(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    bool same=false;
    if(f!=INVALID_HANDLE_VALUE){
        if(GetFileSize(f,nullptr)==575920){
            HANDLE m=CreateFileMapping(f,nullptr,PAGE_READONLY,0,0,nullptr);
            if(m){
                auto view=MapViewOfFile(m,FILE_MAP_READ,0,0,575920);
                if(view){same=!memcmp(view,data,575920);UnmapViewOfFile(view);}
                CloseHandle(m);
            }
        }
        CloseHandle(f);
    }
    if(!same){
        wchar_t tmp[MAX_PATH];
        lstrcpy(tmp,path);
        lstrcat(tmp,L".tmp");
        HANDLE out=CreateFile(tmp,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out==INVALID_HANDLE_VALUE)return nullptr;
        DWORD written=0;
        bool ok=WriteFile(out,data,575920,&written,nullptr) && written==575920;
        CloseHandle(out);
        if(!ok || !MoveFileEx(tmp,path,MOVEFILE_REPLACE_EXISTING)){
            DeleteFile(tmp);
            return nullptr;
        }
    }
    f=CreateFile(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return nullptr;
    constexpr BYTE expected[]={0xee,0x40,0x51,0xd9,0xe1,0x80,0x5d,0xc9,0xb9,0x40,0xca,0xa7,0x78,0x16,0x42,0x3f,
        0x9c,0xba,0x31,0xa9,0xf9,0xb5,0xea,0x51,0xdb,0x84,0x04,0x05,0xd3,0x65,0xd1,0x9c};
    HMODULE module=nullptr;
    if(GetFileSize(f,nullptr)==575920){
        HANDLE map=CreateFileMapping(f,nullptr,PAGE_READONLY,0,0,nullptr);
        if(map){
            auto bytes=(const BYTE*)MapViewOfFile(map,FILE_MAP_READ,0,0,575920);
            BYTE digest[32]; DWORD count=sizeof(digest);
            if(bytes){
                if(CryptHashCertificate2(L"SHA256",0,nullptr,bytes,575920,digest,&count)
                   && !memcmp(expected,digest,sizeof(expected)))
                    module=LoadLibraryEx(path,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
                UnmapViewOfFile(bytes);
            }
            CloseHandle(map);
        }
    }
    CloseHandle(f);
    return module;
}
BOOL CALLBACK clearBar(HWND h,LPARAM){
    wchar_t cls[64]{};
    GetClassName(h,cls,64);
    if(!lstrcmp(cls,L"Shell_TrayWnd") || !lstrcmp(cls,L"Shell_SecondaryTrayWnd")){
        constexpr int solidColor=1;
        service->SetTaskbarAppearance(h,solidColor,0);
        service->SetTaskbarBorderVisibility(h,FALSE);
    }
    return TRUE;
}
}
bool active(){return service!=nullptr;}
void apply(){if(service)EnumWindows(clearBar,0);}
bool enable(){
    if(service)return true;
    HWND primary=FindWindow(L"Shell_TrayWnd",nullptr);
    if(!primary)return false;
    static HMODULE module=nullptr;
    if(!module)module=loadComponent();
    if(!module)return false;
    using Connect=HRESULT (*)(HWND,REFIID,void**);
    auto connect=reinterpret_cast<Connect>(GetProcAddress(module,"InjectExplorerTAP"));
    Service* candidate=nullptr;
    if(!connect || FAILED(connect(primary,iid,(void**)&candidate)) || !candidate)return false;
    if(FAILED(candidate->RestoreAllTaskbarsToDefaultWhenProcessDies(GetCurrentProcessId()))){
        candidate->Release();
        return false;
    }
    service=candidate;
    apply();
    return true;
}
void disable(){
    if(service){
        service->RestoreAllTaskbarsToDefault();
        service->Release();
        service=nullptr;
    }
}
}


