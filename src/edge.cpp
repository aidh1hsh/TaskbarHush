#include "taskbarhush.h"
#include <vector>
#include <algorithm>
struct Guard { HWND bar, shield; bool seen; };
std::vector<Guard> guards;
bool hidden(RECT b,RECT m){
    return b.bottom>m.bottom && b.top>=m.bottom-8 && b.top<=m.bottom && b.bottom-b.top>12;
}
BOOL CALLBACK scan(HWND h,LPARAM){
    wchar_t cls[64];
    GetClassName(h,cls,64);
    if(lstrcmp(cls,L"Shell_TrayWnd") && lstrcmp(cls,L"Shell_SecondaryTrayWnd"))return TRUE;
    RECT b{};
    MONITORINFO mi{sizeof(mi)};
    if(!IsWindowVisible(h)||!GetWindowRect(h,&b)||!GetMonitorInfo(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return TRUE;
    RECT m=mi.rcMonitor;
    if(!hidden(b,m))return TRUE;
    int y=std::min(b.top,m.bottom-1);
    auto it=std::find_if(guards.begin(),guards.end(),[h](Guard g){return g.bar==h;});
    if(it==guards.end()){
        HWND w=CreateWindowEx(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,
          L"STATIC",L"TaskbarHushEdge",WS_POPUP,m.left,y,m.right-m.left,m.bottom-y,owner,nullptr,GetModuleHandle(nullptr),nullptr);
        if(!w)return TRUE;
        SetLayeredWindowAttributes(w,0,1,LWA_ALPHA);
        guards.push_back({h,w,true});
        it=guards.end()-1;
    }
    it->seen=true;
    RECT r{};
    GetWindowRect(it->shield,&r);
    if(!IsWindowVisible(it->shield)||r.top!=y||r.left!=m.left||r.right!=m.right||r.bottom!=m.bottom)
        SetWindowPos(it->shield,HWND_TOPMOST,m.left,y,m.right-m.left,m.bottom-y,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    return TRUE;
}
void refresh(){
    for(auto &g:guards)g.seen=false;
    APPBARDATA data{sizeof(data)};
    if(!paused && (SHAppBarMessage(ABM_GETSTATE,&data)&ABS_AUTOHIDE))EnumWindows(scan,0);
    for(auto i=guards.begin();i!=guards.end();){
        if(!i->seen){DestroyWindow(i->shield);i=guards.erase(i);}
        else ++i;
    }
}
