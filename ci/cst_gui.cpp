// CST 0.14 native Win32 launcher. Existing console worker owns profile locks.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>
#include <vector>
#include <stdexcept>
#include <cwctype>
#include <sstream>
namespace fs=std::filesystem;
namespace {
enum { MODE=100, NAME, IP, VISUAL, WORLD, NPC, INV, INTERACT, DOORS, PLAY, STOP, FOLDER, STATUS };
HWND window,mode,name,ip,visual,world,npc,inv,interact,doors,play,stop_button,status;
HFONT font=nullptr;
fs::path root;
HANDLE server=nullptr;
std::vector<HANDLE> games;
std::wstring server_ip;
std::wstring server_name;
std::wstring get(HWND w){int n=GetWindowTextLengthW(w);std::wstring s(n+1,L'\0');GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;}
bool checked(HWND w){return SendMessageW(w,BM_GETCHECK,0,0)==BST_CHECKED;}
void set(HWND w,bool b){SendMessageW(w,BM_SETCHECK,b?BST_CHECKED:BST_UNCHECKED,0);}
void message(const std::wstring& s){SetWindowTextW(status,s.c_str());}
bool token(const std::wstring& s){return !s.empty()&&s.size()<=48&&s.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::wstring::npos;}
bool ipv4(const std::wstring& s){std::wistringstream in(s);std::wstring p;int n=0;while(std::getline(in,p,L'.')){if(p.empty()||p.size()>3||p.find_first_not_of(L"0123456789")!=std::wstring::npos||std::stoi(p)>255)return false;++n;}return n==4&&!s.empty()&&s.back()!=L'.';}
bool active(HANDLE h){return h&&WaitForSingleObject(h,0)==WAIT_TIMEOUT;}
std::wstring quote(const std::wstring& s){return L"\""+s+L"\"";}
HANDLE spawn(const fs::path& exe,const std::wstring& args,DWORD flags){
    if(!fs::is_regular_file(exe)){message(L"Missing executable: "+exe.filename().wstring());return nullptr;}
    auto cmd=quote(exe.wstring())+L" "+args;
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,flags,nullptr,root.c_str(),&si,&pi)){
        message(L"Launch failed. Windows error "+std::to_wstring(GetLastError())+L". Check permissions and installation.");
        return nullptr;
    }
    CloseHandle(pi.hThread);return pi.hProcess;
}
void cleanup(){
    for(auto i=games.begin();i!=games.end();){if(!active(*i)){DWORD code=0;GetExitCodeProcess(*i,&code);CloseHandle(*i);i=games.erase(i);if(code)message(L"Game launcher exited with error "+std::to_wstring(code)+L". See its console.");}else ++i;}
    if(server&&!active(server)){CloseHandle(server);server=nullptr;message(L"Server stopped. Check server console.");}
    EnableWindow(stop_button,server&&games.empty());
    EnableWindow(play,games.empty());
}
bool start_server(const std::wstring& bind,const std::wstring& owner){
    if(active(server)){if(server_ip!=bind||server_name!=owner){message(L"Stop the current server before changing address or host name.");return false;}return true;}
    server=spawn(root/L"bin"/L"cst_server.exe",bind+L" 27040 "+owner,CREATE_NEW_CONSOLE);
    if(server){server_ip=bind;server_name=owner;}
    return server!=nullptr;
}
std::wstring options(bool local){
    std::wstring s=local?L" --local":L"";
    if(checked(visual))s+=L" --visual";
    if(local&&checked(world))s+=L" --world";
    if(local&&checked(npc))s+=L" --living";
    if(local&&checked(inv))s+=L" --inventory";
    if(local&&checked(interact))s+=L" --interactions";
    if(local&&checked(interact)&&checked(doors))s+=L" --doors";
    if(local&&!checked(world))s+=L" --no-world";
    return s;
}
bool launch(const std::wstring& role,const std::wstring& address,const std::wstring& player,bool local){
    auto h=spawn(root/L"bin"/L"cst_launcher.exe",role+L" "+address+L" --name "+player+options(local),CREATE_NEW_CONSOLE);
    if(h)games.push_back(h);return h!=nullptr;
}
int selected(){return (int)SendMessageW(mode,CB_GETCURSEL,0,0);}
void refresh_mode(){
    int m=selected();bool local=m==2;bool multi=m<=2;
    EnableWindow(name,m==0||m==1||m==4);EnableWindow(ip,m==0||m==1||m==4);
    EnableWindow(visual,multi);
    for(HWND w:{world,npc,inv,interact,doors})EnableWindow(w,local);
    if(!local)EnableWindow(doors,FALSE);
    if(m==2)SetWindowTextW(name,L"Host / Guest");
    else if(m==1)SetWindowTextW(name,L"Guest");
    else SetWindowTextW(name,L"Host");
    SetWindowTextW(ip,L"127.0.0.1");
}
void run(){
    cleanup();if(!games.empty())return;
    if(!fs::is_regular_file(root/L"fsgame.ltx")){message(L"Put CST_LAUNCHER.exe in the game folder, next to fsgame.ltx.");return;}
    int m=selected();auto player=get(name),address=get(ip);
    if(m==3){
        auto h=spawn(root/L"bin"/L"cst_launcher.exe",L"--single",CREATE_NEW_CONSOLE);
        if(h){games.push_back(h);message(L"Single player started. Network disabled.");}return;
    }
    if(m==2){
        if(!start_server(L"127.0.0.1",L"Host"))return;
        if(!launch(L"host",L"127.0.0.1",L"Host",true))return;
        if(!launch(L"guest",L"127.0.0.1",L"Guest",true)){message(L"Host launched; Guest failed. Close the host before retrying.");return;}
        message(L"Two isolated profiles launched. Load the same map in both windows.");return;
    }
    if(!token(player)||!ipv4(address)||address==L"0.0.0.0"){message(L"Use an IPv4 address and a name of 1-48 Latin letters, digits, _ or -.");return;}
    if(m==0||m==4){
        if(address!=L"127.0.0.1"){
            if(MessageBoxW(window,L"This experimental server has no authentication. Only bind to your own trusted private LAN address. Continue?",L"LAN server",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
        }
        if(!start_server(address,player))return;
        if(m==4){message(L"Server started in a separate console.");return;}
    }
    if(launch(m==0?L"host":L"guest",address,player,false))message(L"Game launched. Load a save to connect.");
}
HWND control(const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,int id=0){
    HWND c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
LRESULT CALLBACK wndproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:
        window=h;font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        control(L"STATIC",L"CLEAR SKY TOGETHER  /  0.14.0",0,22,18,520,30);
        control(L"STATIC",L"Game mode",0,22,65,112,25);
        mode=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,145,60,384,210,MODE);
        for(auto s:{L"Host a game",L"Join a server",L"Local two-player test",L"Single player",L"Server only"})SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)s);
        SendMessageW(mode,CB_SETCURSEL,2,0);
        control(L"STATIC",L"Player name",0,22,105,112,25);
        name=control(L"EDIT",L"Host",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,145,100,384,28,NAME);SendMessageW(name,EM_SETLIMITTEXT,48,0);
        control(L"STATIC",L"IPv4 address",0,22,143,112,25);
        ip=control(L"EDIT",L"127.0.0.1",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,145,138,384,28,IP);SendMessageW(ip,EM_SETLIMITTEXT,15,0);
        control(L"BUTTON",L"Local test options",BS_GROUPBOX,15,185,522,225);
        visual=control(L"BUTTON",L"Player models and animations",BS_AUTOCHECKBOX|WS_TABSTOP,30,208,485,26,VISUAL);
        world=control(L"BUTTON",L"Host clock and weather (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,240,485,26,WORLD);
        npc=control(L"BUTTON",L"NPC and mutant previews (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,272,485,26,NPC);
        inv=control(L"BUTTON",L"Shared inventory lab (virtual items)",BS_AUTOCHECKBOX|WS_TABSTOP,30,304,485,26,INV);
        interact=control(L"BUTTON",L"World interaction telemetry",BS_AUTOCHECKBOX|WS_TABSTOP,30,336,485,26,INTERACT);
        doors=control(L"BUTTON",L"Apply matching paused door animations (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,368,485,26,DOORS);
        set(visual,true);set(world,true);set(interact,true);
        play=control(L"BUTTON",L"PLAY",BS_DEFPUSHBUTTON|WS_TABSTOP,22,425,247,40,PLAY);
        stop_button=control(L"BUTTON",L"Stop owned server",WS_TABSTOP,280,425,249,40,STOP);
        control(L"BUTTON",L"Open game folder",WS_TABSTOP,22,477,507,30,FOLDER);
        status=control(L"STATIC",L"Ready. Local test uses existing separate profiles.",SS_LEFT,22,521,507,60,STATUS);
        refresh_mode();SetTimer(h,1,500,nullptr);cleanup();return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==MODE&&HIWORD(wp)==CBN_SELCHANGE)refresh_mode();
        if(LOWORD(wp)==PLAY){try{run();cleanup();}catch(const std::exception&){message(L"Could not launch. Check game folder and permissions.");}}
        if(LOWORD(wp)==STOP){cleanup();if(server&&games.empty()&&MessageBoxW(h,L"Stop this server? Connected clients may lose their session.",L"Stop server",MB_YESNO|MB_ICONWARNING)!=IDYES)break;
            if(server&&games.empty()){TerminateProcess(server,0);WaitForSingleObject(server,2000);CloseHandle(server);server=nullptr;message(L"Server stopped.");}cleanup();}
        if(LOWORD(wp)==FOLDER){ShellExecuteW(h,L"open",root.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
        return 0;
    case WM_TIMER:cleanup();return 0;
    case WM_DESTROY:KillTimer(h,1);for(auto p:games)CloseHandle(p);if(server)CloseHandle(server);if(font)DeleteObject(font);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){
    wchar_t file[32768]{};auto n=GetModuleFileNameW(nullptr,file,32768);if(!n||n>=32768)return 1;
    root=fs::path(file).parent_path();
    if(std::wstring(GetCommandLineW()).find(L"--self-test")!=std::wstring::npos)return token(L"Host_1")&&!token(L"bad name")&&ipv4(L"127.0.0.1")&&!ipv4(L"999.0.0.1")?0:1;
    HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\CST_Launcher_014");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){if(mutex)CloseHandle(mutex);MessageBoxW(nullptr,L"Launcher already open.",L"CST",MB_OK);return 1;}
    WNDCLASSW c{};c.lpfnWndProc=wndproc;c.hInstance=inst;c.lpszClassName=L"CSTLauncher014";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    if(!RegisterClassW(&c)){CloseHandle(mutex);return 1;}
    HWND h=CreateWindowW(c.lpszClassName,L"Clear Sky Together",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,570,630,nullptr,nullptr,inst,nullptr);
    if(!h){CloseHandle(mutex);return 1;}ShowWindow(h,show);UpdateWindow(h);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    CloseHandle(mutex);return (int)msg.wParam;
}
