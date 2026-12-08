// CST 0.14 native Win32 launcher. Existing console worker owns profile locks.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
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
enum { MODE=100, NAME, IP, VISUAL, WORLD, NPC, INV, INTERACT, DOORS, NATIVE_NPC, IDLE, HEALTH, LIFE, BUSY, ZONE, PARTY, PLAY, STOP, FOLDER, STATUS };
HWND window,mode,name,ip,visual,world,npc,inv,interact,doors,native_npc,idle,health,life,busy,zone,party,play,stop_button,status;
HFONT font=nullptr;
fs::path root;
HANDLE server=nullptr;
std::vector<HANDLE> games;
std::wstring server_ip;
bool server_persistent=false;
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
    if(!fs::is_regular_file(exe)){message(L"Отсутствует файл "+exe.filename().wstring());return nullptr;}
    auto cmd=quote(exe.wstring())+L" "+args;
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,flags,nullptr,root.c_str(),&si,&pi)){
        message(L"Ошибка запуска Windows "+std::to_wstring(GetLastError())+L". Проверьте права доступа и установку игры.");
        return nullptr;
    }
    CloseHandle(pi.hThread);return pi.hProcess;
}
void cleanup(){
    for(auto i=games.begin();i!=games.end();){if(!active(*i)){DWORD code=0;GetExitCodeProcess(*i,&code);CloseHandle(*i);i=games.erase(i);if(code)message(L"Запуск игры завершился с кодом "+std::to_wstring(code)+L". Подробности в окне консоли.");}else ++i;}
    if(server&&!active(server)){CloseHandle(server);server=nullptr;message(L"Сервер остановлен. Подробности в его консоли.");}
    EnableWindow(stop_button,server&&games.empty());
    EnableWindow(play,games.empty());
}
bool tcp_ready(const std::wstring& address,DWORD timeout_ms){
    WSADATA data{};
    if(WSAStartup(MAKEWORD(2,2),&data)!=0)return false;
    bool ok=false;
    SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(s!=INVALID_SOCKET){
        sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(27040);
        u_long nonblocking=1;
        if(InetPtonW(AF_INET,address.c_str(),&dest.sin_addr)==1&&ioctlsocket(s,FIONBIO,&nonblocking)==0){
            if(connect(s,reinterpret_cast<sockaddr*>(&dest),sizeof(dest))==0)ok=true;
            else if(WSAGetLastError()==WSAEWOULDBLOCK){
                fd_set w,e;FD_ZERO(&w);FD_ZERO(&e);FD_SET(s,&w);FD_SET(s,&e);
                timeval tv{long(timeout_ms/1000),long(timeout_ms%1000)*1000};
                if(select(0,nullptr,&w,&e,&tv)>0&&FD_ISSET(s,&w)&&!FD_ISSET(s,&e)){
                    int err=0,len=sizeof(err);
                    ok=getsockopt(s,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&len)==0&&err==0;
                }
            }
        }
        closesocket(s);
    }
    WSACleanup();return ok;
}
bool start_server(const std::wstring& bind,const std::wstring& owner,bool persistent=true){
    if(active(server)){if(server_ip!=bind||server_name!=owner||server_persistent!=persistent){message(L"Чтобы изменить адрес или позывной хоста, сначала остановите сервер.");return false;}return true;}
    server=spawn(root/L"bin"/L"csce_server.exe",bind+L" 27040 "+owner+(persistent?L" --persistent":L""),CREATE_NEW_CONSOLE);
    if(!server)return false;
    server_ip=bind;server_name=owner;server_persistent=persistent;
    for(unsigned attempt=0;attempt<20&&active(server);++attempt){
        if(tcp_ready(bind,100)&&active(server))return true;
        WaitForSingleObject(server,50);
    }
    message(L"Сервер не открыл TCP-порт 27040. Проверьте адрес Radmin и окно сервера.");
    if(active(server))TerminateProcess(server,1);
    WaitForSingleObject(server,1000);CloseHandle(server);server=nullptr;
    return false;
}
std::wstring options(bool local,bool isolated_lan){
    std::wstring s=local?L" --local":isolated_lan?L" --isolated-lan":L"";
    if(checked(party))s+=L" --party-travel";
    if(checked(visual))s+=L" --visual";
    if((local||isolated_lan)&&checked(world))s+=L" --world";
    if((local||isolated_lan)&&checked(npc)&&!checked(native_npc)&&!checked(idle)&&!checked(health)&&!checked(life)&&!checked(busy))s+=L" --living";
    if((local||isolated_lan)&&checked(native_npc))s+=L" --native-npc";
    if((local||isolated_lan)&&checked(idle))s+=L" --host-idle";
    if((local||isolated_lan)&&checked(health))s+=L" --npc-health";
    if((local||isolated_lan)&&checked(life))s+=L" --npc-life";
    if((local||isolated_lan)&&checked(busy))s+=L" --npc-busy";
    if((local||isolated_lan)&&checked(zone))s+=L" --zone-reconcile";
    if((local||isolated_lan)&&checked(inv))s+=L" --inventory";
    if((local||isolated_lan)&&checked(interact))s+=L" --interactions";
    if((local||isolated_lan)&&checked(interact)&&checked(doors))s+=L" --doors";
    if((local||isolated_lan)&&!checked(world))s+=L" --no-world";
    return s;
}
bool launch(const std::wstring& role,const std::wstring& address,const std::wstring& player,bool local,bool isolated_lan=false){
    auto h=spawn(root/L"bin"/L"csce_launcher.exe",role+L" "+address+L" --name "+player+options(local,isolated_lan),CREATE_NEW_CONSOLE);
    if(h)games.push_back(h);return h!=nullptr;
}
int selected(){return (int)SendMessageW(mode,CB_GETCURSEL,0,0);}
void update_dependencies(){
    const int m=selected();const bool multi=m<=2||m==5||m==6;
    const bool native=checked(native_npc)||checked(idle)||checked(health)||checked(life)||checked(busy);
    if(native)set(npc,false);
    EnableWindow(npc,multi&&!native);
    if(!checked(interact))set(doors,false);
    EnableWindow(doors,multi&&checked(interact));
}
void refresh_mode(){
    int m=selected();bool local=m==2;bool isolated_lan=m==0||m==1||m==5||m==6;bool multi=m<=2||isolated_lan;
    EnableWindow(name,m==0||m==1||m==4||isolated_lan);EnableWindow(ip,m==0||m==1||m==4||isolated_lan);
    EnableWindow(visual,multi); EnableWindow(party,multi);
    for(HWND w:{world,npc,inv,interact,doors,native_npc,idle,health,life,busy,zone})EnableWindow(w,multi);
    if(m==2)SetWindowTextW(name,L"Хост и гость");
    else if(m==1||m==6)SetWindowTextW(name,L"Guest");
    else SetWindowTextW(name,L"Host");
    SetWindowTextW(ip,L"127.0.0.1");
    update_dependencies();
}
void run(){
    cleanup();if(!games.empty())return;
    if(!fs::is_regular_file(root/L"fsgame.ltx")){message(L"Поместите CST_LAUNCHER.exe в папку игры рядом с fsgame.ltx.");return;}
    int m=selected();auto player=get(name),address=get(ip);
    const bool isolated_lan=m==0||m==1||m==5||m==6;
    if(m==5)m=0;else if(m==6)m=1;
    if(m==3){
        auto h=spawn(root/L"bin"/L"csce_launcher.exe",L"--single",CREATE_NEW_CONSOLE);
        if(h){games.push_back(h);message(L"Запущена одиночная игра.");}return;
    }
    if(m==2){
        if(!start_server(L"127.0.0.1",L"Host",false))return;
        if(!launch(L"host",L"127.0.0.1",L"Host",true))return;
        if(!launch(L"guest",L"127.0.0.1",L"Guest",true)){message(L"Хост запущен. Запуск гостя не удался. Закройте игру хоста и попробуйте снова.");return;}
        message(L"Оба профиля запущены. Загрузите одну и ту же локацию в обоих окнах.");return;
    }
    if(!token(player)||!ipv4(address)||address==L"0.0.0.0"){message(L"Введите IPv4-адрес и позывной длиной от 1 до 48 знаков. Допустимы латинские буквы, цифры, дефис и подчёркивание.");return;}
    if(m==0||m==4){
        if(address!=L"127.0.0.1"){
            if(MessageBoxW(window,L"Сервер не проверяет личность игроков. Используйте адрес своего компьютера в доверенной локальной сети. Запустить сервер?",L"Сервер локальной сети",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
        }
        if(!start_server(address,player))return;
        if(m==4){message(L"Сервер запущен в отдельном окне.");return;}
    }
    if(m==1&&!tcp_ready(address,800)){
        message(L"Нет соединения с TCP 27040. Проверьте IP хоста, Radmin и запущен ли сервер.");
        return;
    }
    if(launch(m==0?L"host":L"guest",address,player,false,isolated_lan))message(L"Игра запущена. Загрузите сохранение для подключения.");
}
HWND control(const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,int id=0){
    HWND c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);return c;
}
LRESULT CALLBACK wndproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:
        window=h;font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        control(L"STATIC",L"CLEAR SKY: COOPERATIVE EDITION  /  0.79.0",0,22,8,520,30);
        control(L"STATIC",L"Режим игры",0,22,47,112,25);
        mode=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,145,42,384,210,MODE);
        for(auto s:{L"Создать игру",L"Подключиться к серверу",L"Два игрока на одном компьютере",L"Одиночная игра",L"Только сервер",L"Создать LAN-тест (отдельный профиль)",L"Подключиться к LAN-тесту (отдельный профиль)"})SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)s);
        SendMessageW(mode,CB_SETCURSEL,2,0);
        control(L"STATIC",L"Позывной",0,22,85,112,25);
        name=control(L"EDIT",L"Host",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,145,80,384,28,NAME);SendMessageW(name,EM_SETLIMITTEXT,48,0);
        control(L"STATIC",L"IPv4-адрес",0,22,123,112,25);
        ip=control(L"EDIT",L"127.0.0.1",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,145,118,384,28,IP);SendMessageW(ip,EM_SETLIMITTEXT,15,0);
        control(L"BUTTON",L"Настройки совместной игры",BS_GROUPBOX,15,161,522,328);
        visual=control(L"BUTTON",L"Модели и анимации игроков",BS_AUTOCHECKBOX|WS_TABSTOP,30,185,485,22,VISUAL);
        world=control(L"BUTTON",L"Время и погода хоста (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,208,485,22,WORLD);
        npc=control(L"BUTTON",L"Визуальные копии NPC и мутантов (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,231,485,22,NPC);
        inv=control(L"BUTTON",L"Тестовый инвентарь с виртуальными предметами",BS_AUTOCHECKBOX|WS_TABSTOP,30,254,485,22,INV);
        interact=control(L"BUTTON",L"Сведения о взаимодействии с объектами",BS_AUTOCHECKBOX|WS_TABSTOP,30,277,485,22,INTERACT);
        doors=control(L"BUTTON",L"Положение остановленных дверей (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,300,485,22,DOORS);
        native_npc=control(L"BUTTON",L"Позиции игровых NPC вместо копий (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,323,485,22,NATIVE_NPC);
        idle=control(L"BUTTON",L"Управление бездействующими NPC (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,346,485,22,IDLE);
        health=control(L"BUTTON",L"Здоровье несюжетных NPC (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,369,485,22,HEALTH);
        life=control(L"BUTTON",L"Синхронизация гибели мутантов (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,392,485,22,LIFE);
        busy=control(L"BUTTON",L"Блокировка диалога с занятым у хоста NPC",BS_AUTOCHECKBOX|WS_TABSTOP,30,415,485,22,BUSY);
        zone=control(L"BUTTON",L"Перемещения A-Life вне карты (эксперимент)",BS_AUTOCHECKBOX|WS_TABSTOP,30,438,485,22,ZONE);
        party=control(L"BUTTON",L"Совместный переход между локациями",BS_AUTOCHECKBOX|WS_TABSTOP,30,461,485,22,PARTY);
        set(party,true);
        set(visual,true);set(world,true);set(interact,true);
        for(HWND w:{inv,doors,native_npc,idle,health,life,busy,zone})set(w,true);
        set(npc,false); // native NPC mode takes precedence over render-only duplicates
        play=control(L"BUTTON",L"Играть",BS_DEFPUSHBUTTON|WS_TABSTOP,22,500,247,40,PLAY);
        stop_button=control(L"BUTTON",L"Остановить сервер",WS_TABSTOP,280,500,249,40,STOP);
        control(L"BUTTON",L"Открыть папку игры",WS_TABSTOP,22,550,507,30,FOLDER);
        status=control(L"STATIC",L"Для игры вдвоём на одном компьютере используются отдельные профили хоста и гостя.",SS_LEFT,22,596,507,74,STATUS);
        refresh_mode();SetTimer(h,1,500,nullptr);cleanup();return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==MODE&&HIWORD(wp)==CBN_SELCHANGE)refresh_mode();
        if(LOWORD(wp)==NATIVE_NPC||LOWORD(wp)==IDLE||LOWORD(wp)==HEALTH||LOWORD(wp)==LIFE||LOWORD(wp)==BUSY||LOWORD(wp)==INTERACT)update_dependencies();
        if(LOWORD(wp)==PLAY){try{run();cleanup();}catch(const std::exception&){message(L"Не удалось запустить игру. Проверьте папку игры и права доступа.");}}
        if(LOWORD(wp)==STOP){cleanup();if(server&&games.empty()&&MessageBoxW(h,L"Остановить сервер? Подключённые игроки потеряют соединение.",L"Остановка сервера",MB_YESNO|MB_ICONWARNING)!=IDYES)break;
            if(server&&games.empty()){TerminateProcess(server,0);WaitForSingleObject(server,2000);CloseHandle(server);server=nullptr;message(L"Сервер остановлен.");}cleanup();}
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
    HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\CST_Launcher_0160");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){if(mutex)CloseHandle(mutex);MessageBoxW(nullptr,L"Лаунчер уже открыт.",L"CST",MB_OK);return 1;}
    WNDCLASSW c{};c.lpfnWndProc=wndproc;c.hInstance=inst;c.lpszClassName=L"CSTLauncher0160";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    if(!RegisterClassW(&c)){CloseHandle(mutex);return 1;}
    HWND h=CreateWindowW(c.lpszClassName,L"Clear Sky: Cooperative Edition",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,570,722,nullptr,nullptr,inst,nullptr);
    if(!h){CloseHandle(mutex);return 1;}ShowWindow(h,show);UpdateWindow(h);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    CloseHandle(mutex);return (int)msg.wParam;
}
