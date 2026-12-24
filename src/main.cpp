#include "taskbarhush.h"
// Shared with the original app to prevent two edge guards running together.
constexpr wchar_t name[]=L"WinBar.Edge.09B3";
HWND owner;
UINT restart;
bool paused;
NOTIFYICONDATA icon{};
void warning(const wchar_t* message){
    auto tip=icon;
    tip.uFlags=NIF_INFO;
    tip.dwInfoFlags=NIIF_WARNING;
    lstrcpy(tip.szInfoTitle,L"TaskbarHush");
    lstrcpyn(tip.szInfo,message,128);
    Shell_NotifyIcon(NIM_MODIFY,&tip);
}
void enableClear(){
    if(!appearance::enable()){
        warning(L"任务栏透明启动失败。请检查用户缓存目录权限或稍后重试。");
        return;
    }
    SetTimer(owner,2,750,nullptr);
}
void tray(DWORD op){
    lstrcpy(icon.szTip,L"TaskbarHush");
    Shell_NotifyIcon(op,&icon);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==restart && restart){tray(NIM_ADD);if(appearance::active()){appearance::disable();enableClear();}return 0;}
    switch(msg){
    case WM_DISPLAYCHANGE:case WM_THEMECHANGED:
        if(appearance::active())SetTimer(h,2,750,nullptr);
        break;
    case WM_TIMER:
        if(wp==1)refresh();
        if(wp==2){KillTimer(h,2);appearance::apply();}
        return 0;
    case WM_APP+1:
        if(lp==WM_RBUTTONUP||lp==WM_LBUTTONUP){
            POINT p;GetCursorPos(&p);
            HMENU menu=CreatePopupMenu();
            AppendMenu(menu,MF_STRING,1,paused?L"恢复鼠标拦截":L"暂停鼠标拦截");
            AppendMenu(menu,MF_STRING|(appearance::active()?MF_CHECKED:0),4,L"任务栏透明（可选）");
            AppendMenu(menu,MF_STRING|(startup()==1?MF_CHECKED:0),3,startup()==2?L"将开机自启切换到当前位置":L"开机自启");
            AppendMenu(menu,MF_SEPARATOR,0,nullptr);
            AppendMenu(menu,MF_STRING,2,L"退出 TaskbarHush");
            SetForegroundWindow(h);
            int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,h,nullptr);
            DestroyMenu(menu);
            PostMessage(h,WM_NULL,0,0);
            if(cmd==1){paused=!paused;WritePrivateProfileString(L"TaskbarHush",L"Paused",paused?L"1":L"0",ini);refresh();tray(NIM_MODIFY);}
            if(cmd==2){DestroyWindow(h);return 0;}
            if(cmd==3 && !toggleStartup())warning(L"无法修改开机自启，请检查目录权限和同名启动项。");
            if(cmd==4){
                if(!appearance::active() && MessageBox(h,
                    L"此功能会加载 ExplorerTAP。若正在使用 TranslucentTB 等美化工具，请保持关闭。继续开启吗？",
                    L"TaskbarHush",MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION)!=IDYES)return 0;
                if(appearance::active())appearance::disable();
                else enableClear();
                if(!WritePrivateProfileString(L"TaskbarHush",L"Transparent",appearance::active()?L"1":L"0",ini))
                    warning(L"无法保存透明设置，请检查用户配置目录写入权限。");
            }
        }
        return 0;
    case WM_DESTROY:appearance::disable();Shell_NotifyIcon(NIM_DELETE,&icon);PostQuitMessage(0);return 0;
    }
    return DefWindowProc(h,msg,wp,lp);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!lstrcmpA(args,"--stop")){HWND h=FindWindow(name,nullptr);if(h)PostMessage(h,WM_CLOSE,0,0);return 0;}
    if(!CreateMutex(nullptr,FALSE,name)||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    if(!initSettings())return 1;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    WNDCLASS wc{};wc.lpfnWndProc=proc;wc.lpszClassName=name;wc.hInstance=inst;
    wc.hIcon=LoadIcon(inst,MAKEINTRESOURCE(1));
    RegisterClass(&wc);
    restart=RegisterWindowMessage(L"TaskbarCreated");
    owner=CreateWindow(name,name,WS_POPUP,0,0,0,0,nullptr,nullptr,inst,nullptr);
    if(!owner)return 1;
    icon.cbSize=sizeof(icon);icon.hWnd=owner;icon.uID=1;icon.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    icon.uCallbackMessage=WM_APP+1;
    icon.hIcon=(HICON)LoadImage(inst,MAKEINTRESOURCE(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    tray(NIM_ADD);
    refresh();
    SetTimer(owner,1,250,nullptr);
    if(GetPrivateProfileInt(L"TaskbarHush",L"Transparent",0,ini))enableClear();
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
    CoUninitialize();
    return 0;
}


