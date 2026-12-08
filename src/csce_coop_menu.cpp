// CST 0.79.0 Cooperative setup window. No direct game-engine mutation.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <iterator>
#include "csce_coop_menu_model.hpp"
#include "csce_persistent_world.hpp"
#include "csce_browser_win.hpp"
#include "csce_pre_session.hpp"
#include "csce_local_service.hpp"
#include "csce_transition_gate.hpp"
#include <cstdlib>
#include <future>
#include <algorithm>
#include <stdexcept>
namespace fs=std::filesystem;
using csce_coop_menu::Mode;
namespace {
enum { MODE=100, CAMPAIGN, PLAYER, ADDRESS, SLOTS, START, STATUS, REFRESH, BROWSER_LIST, BROWSER_ADD, BROWSER_REMOVE, BROWSER_REFRESH, BETA_CHECK };
HWND window,mode,campaign,player,address,slots,start,status;
HFONT font=nullptr;
HANDLE parent=nullptr,server=nullptr,worker=nullptr;
ULONGLONG server_started=0;
std::wstring pending_worker;
fs::path root;
std::map<std::string,csce_catalog::Record> campaigns;
std::wstring wide(const std::string& s){return {s.begin(),s.end()};}
std::string ascii(const std::wstring& s){
    std::string out;for(wchar_t c:s){if(c>127)return {};out.push_back(static_cast<char>(c));}return out;
}
std::wstring get(HWND w){
    const int n=GetWindowTextLengthW(w);std::wstring s(n+1,L'\0');
    GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;
}
void message(const wchar_t* s){SetWindowTextW(status,s);}
bool running(HANDLE h){return h&&WaitForSingleObject(h,0)==WAIT_TIMEOUT;}
void close(HANDLE& h){if(h){CloseHandle(h);h=nullptr;}}
Mode selected(){return static_cast<Mode>(SendMessageW(mode,CB_GETCURSEL,0,0));}
HANDLE spawn(const wchar_t* binary,const std::wstring& args){
    const auto exe=root/L"bin"/binary;
    if(!fs::is_regular_file(exe))return nullptr;
    auto command=L"\""+exe.wstring()+L"\" "+args;
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,nullptr,root.c_str(),&si,&pi))return nullptr;
    CloseHandle(pi.hThread);return pi.hProcess;
}
void scan(){
    campaigns.clear();
    const auto base=root/L"cst_campaigns";
    if(!fs::is_directory(base))return;
    unsigned inspected=0;
    for(const auto& item:fs::directory_iterator(base)){
        if(++inspected>1024)break;
        if(!item.is_directory()||item.is_symlink())continue;
        const auto file=item.path()/L"campaign.cst";
        if(!fs::is_regular_file(file)||fs::is_symlink(file)||fs::file_size(file)>65536)continue;
        std::ifstream in(file,std::ios::binary);
        if(!in)continue;
        const std::string bytes{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
        std::string raw;csce_catalog::Record record;
        if(!csce_persist::unpack(bytes,raw)||!csce_catalog::decode(raw,record)||
            item.path().filename().wstring()!=L"campaign_"+wide(record.campaign))continue;
        campaigns.emplace(record.campaign,std::move(record));
    }
}
void pick(){
    if(selected()!=Mode::Resume)return;
    const auto i=campaigns.find(ascii(get(campaign)));
    if(i==campaigns.end()){message(L"\u0412\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u0441\u0443\u0449\u0435\u0441\u0442\u0432\u0443\u044e\u0449\u0443\u044e \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u044e.");return;}
    SetWindowTextW(player,wide(i->second.owner).c_str());
    SetWindowTextW(slots,std::to_wstring(i->second.slots).c_str());
    message(L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f \u043d\u0430\u0439\u0434\u0435\u043d\u0430. \u0421\u0435\u0440\u0432\u0435\u0440 \u043f\u0440\u043e\u0432\u0435\u0440\u0438\u0442 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f \u043f\u0440\u0438 \u0437\u0430\u043f\u0443\u0441\u043a\u0435. \u0417\u0430\u0433\u0440\u0443\u0437\u043a\u0430 \u0441\u0435\u0439\u0432\u0430 \u043f\u043e\u043a\u0430 \u0432\u0440\u0443\u0447\u043d\u0443\u044e.");
}
void refresh(){
    scan();
    SendMessageW(campaign,CB_RESETCONTENT,0,0);
    for(const auto& row:campaigns){const auto w=wide(row.first);SendMessageW(campaign,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(w.c_str()));}
    const auto m=selected();const bool host=m==Mode::Create||m==Mode::Resume;
    EnableWindow(campaign,host);EnableWindow(slots,m==Mode::Create);
    EnableWindow(player,m==Mode::Create||m==Mode::Join);EnableWindow(address,m!=Mode::Solo);
    if(m==Mode::Resume){
        if(!campaigns.empty()){SendMessageW(campaign,CB_SETCURSEL,0,0);pick();}
        else message(L"\u0421\u043e\u0445\u0440\u0430\u043d\u0451\u043d\u043d\u044b\u0445 \u0438\u043c\u0435\u043d\u043e\u0432\u0430\u043d\u043d\u044b\u0445 \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u0439 \u043d\u0435\u0442.");
    }else{
        SetWindowTextW(campaign,L"story_01");
        SetWindowTextW(player,m==Mode::Join?L"Guest":L"Host");
        SetWindowTextW(slots,L"4");message(L"\u0422\u043e\u043b\u044c\u043a\u043e \u0434\u043e\u0432\u0435\u0440\u0435\u043d\u043d\u0430\u044f \u043b\u043e\u043a\u0430\u043b\u044c\u043d\u0430\u044f \u0441\u0435\u0442\u044c. \u041b\u0438\u043c\u0438\u0442: 4 \u0438\u0433\u0440\u043e\u043a\u0430.");
    }
}
#include "csce_browser_menu.inc"
#include "csce_beta_menu.inc"
#include "csce_native_handoff.inc"
#include "csce_native_probe.inc"
#include "csce_campaign_boot.hpp"
#include "csce_boot_transfer_win.hpp"
#include "csce_pre_helper.inc"
void launch(){
    if(running(parent)||running(worker)||running(server)||!pending_worker.empty())return;
    close(parent);close(worker);close(server);
    if(!fs::is_regular_file(root/L"fsgame.ltx")||!fs::is_regular_file(root/L"bin"/L"xrEngine.exe")||
        !fs::is_regular_file(root/L"bin"/L"csce_bridge.dll")){
        message(L"\u041d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d\u044b \u043d\u0435\u043e\u0431\u0445\u043e\u0434\u0438\u043c\u044b\u0435 \u0444\u0430\u0439\u043b\u044b \u0438\u0433\u0440\u044b \u0438\u043b\u0438 CST.");return;
    }
    const auto m=selected();auto id=ascii(get(campaign)),name=ascii(get(player)),ip=ascii(get(address));
    unsigned count=0;if(m==Mode::Create&&!csce_catalog::slot_count(ascii(get(slots)),count)){
        message(L"\u041a\u043e\u043b\u0438\u0447\u0435\u0441\u0442\u0432\u043e \u0438\u0433\u0440\u043e\u043a\u043e\u0432: \u043e\u0442 1 \u0434\u043e 4.");return;
    }
    if(m==Mode::Resume){
        scan();const auto i=campaigns.find(id);
        if(i==campaigns.end()){message(L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f \u043e\u0442\u0441\u0443\u0442\u0441\u0442\u0432\u0443\u0435\u0442 \u0438\u043b\u0438 \u043f\u043e\u0432\u0440\u0435\u0436\u0434\u0435\u043d\u0430.");return;}
        name=i->second.owner;count=i->second.slots;
    }
    csce_coop_menu::Plan p;
    if(!csce_coop_menu::plan(m,ip,name,id,count,p)){
        message(L"\u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 IPv4, \u0438\u043c\u044f \u0438 \u0438\u0434\u0435\u043d\u0442\u0438\u0444\u0438\u043a\u0430\u0442\u043e\u0440 \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u0438 (\u043b\u0430\u0442\u0438\u043d\u0438\u0446\u0430, \u0446\u0438\u0444\u0440\u044b, _ \u0438 -).");return;
    }
    if(m==Mode::Join&&!beta_join_ok(ip))return;
    if(m==Mode::Create&&fs::exists(root/L"cst_campaigns"/(L"campaign_"+wide(id)))){
        message(L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f \u0443\u0436\u0435 \u0441\u0443\u0449\u0435\u0441\u0442\u0432\u0443\u0435\u0442. \u0412\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u043f\u0440\u043e\u0434\u043e\u043b\u0436\u0435\u043d\u0438\u0435 \u0438\u043b\u0438 \u0434\u0440\u0443\u0433\u043e\u0435 \u0438\u043c\u044f.");return;
    }
    if(m!=Mode::Solo&&ip!="127.0.0.1"&&MessageBoxW(window,
        L"\u0418\u0441\u043f\u043e\u043b\u044c\u0437\u0443\u0439\u0442\u0435 \u0442\u043e\u043b\u044c\u043a\u043e \u0434\u043e\u0432\u0435\u0440\u0435\u043d\u043d\u0443\u044e \u0447\u0430\u0441\u0442\u043d\u0443\u044e \u0441\u0435\u0442\u044c. \u0421\u0435\u0440\u0432\u0435\u0440 \u043d\u0435 \u0438\u043c\u0435\u0435\u0442 \u0430\u0432\u0442\u043e\u0440\u0438\u0437\u0430\u0446\u0438\u0438. \u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c?",
        L"CST",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
    if(!p.server.empty()){
        server=spawn(L"csce_server.exe",wide(p.server));
        if(!server){message(L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0437\u0430\u043f\u0443\u0441\u0442\u0438\u0442\u044c \u0441\u0435\u0440\u0432\u0435\u0440.");return;}
        pending_worker=wide(p.worker);server_started=GetTickCount64();
        message(L"\u0421\u0435\u0440\u0432\u0435\u0440 \u0437\u0430\u043f\u0443\u0441\u043a\u0430\u0435\u0442\u0441\u044f. \u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435 \u0431\u0443\u0434\u0435\u0442 \u043f\u0440\u043e\u0432\u0435\u0440\u044f\u0442\u044c\u0441\u044f \u0441\u0430\u043c\u043e\u0439 \u0438\u0433\u0440\u043e\u0439.");
    }else{
        worker=spawn(L"csce_launcher.exe",wide(p.worker));
        message(worker?L"\u0418\u0433\u0440\u0430 \u0437\u0430\u043f\u0443\u0441\u043a\u0430\u0435\u0442\u0441\u044f. \u0421\u043e\u0435\u0434\u0438\u043d\u0435\u043d\u0438\u0435 \u0435\u0449\u0451 \u043d\u0435 \u043f\u043e\u0434\u0442\u0432\u0435\u0440\u0436\u0434\u0435\u043d\u043e.":L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u0437\u0430\u043f\u0443\u0441\u0442\u0438\u0442\u044c \u0438\u0433\u0440\u0443.");
    }
}
void tick(){
    if(parent&&!running(parent)){close(parent);message(L"\u0413\u043e\u0442\u043e\u0432\u043e. \u0412\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u0440\u0435\u0436\u0438\u043c \u043a\u043e\u043e\u043f\u0435\u0440\u0430\u0442\u0438\u0432\u0430.");}
    if(server&&!running(server)){
        close(server);pending_worker.clear();message(L"\u0421\u0435\u0440\u0432\u0435\u0440 \u0437\u0430\u0432\u0435\u0440\u0448\u0438\u043b\u0441\u044f. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 \u0435\u0433\u043e \u043a\u043e\u043d\u0441\u043e\u043b\u044c \u0438 \u043f\u043e\u0440\u0442 27040.");
    }
    if(server&&!pending_worker.empty()&&GetTickCount64()-server_started>=1200){
        worker=spawn(L"csce_launcher.exe",pending_worker);pending_worker.clear();
        message(worker?L"\u0418\u0433\u0440\u0430 \u0437\u0430\u043f\u0443\u0441\u043a\u0430\u0435\u0442\u0441\u044f. \u0412\u044b\u0431\u0435\u0440\u0438\u0442\u0435 \u043d\u0443\u0436\u043d\u043e\u0435 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 \u0432 \u043e\u0440\u0438\u0433\u0438\u043d\u0430\u043b\u044c\u043d\u043e\u043c \u043c\u0435\u043d\u044e.":
            L"\u0417\u0430\u043f\u0443\u0441\u043a \u0438\u0433\u0440\u044b \u043d\u0435 \u0443\u0434\u0430\u043b\u0441\u044f. \u0421\u0435\u0440\u0432\u0435\u0440 \u043e\u0441\u0442\u0430\u043b\u0441\u044f \u0432 \u043e\u0442\u0434\u0435\u043b\u044c\u043d\u043e\u0439 \u043a\u043e\u043d\u0441\u043e\u043b\u0438.");
    }
    if(worker&&!running(worker)){close(worker);message(L"\u0418\u0433\u0440\u0430 \u0437\u0430\u0432\u0435\u0440\u0448\u0438\u043b\u0430\u0441\u044c. \u0421\u0435\u0440\u0432\u0435\u0440, \u0435\u0441\u043b\u0438 \u0437\u0430\u043f\u0443\u0449\u0435\u043d, \u043e\u0441\u0442\u0430\u0451\u0442\u0441\u044f \u0432 \u043e\u0442\u0434\u0435\u043b\u044c\u043d\u043e\u0439 \u043a\u043e\u043d\u0441\u043e\u043b\u0438.");}
    browser_tick();
    beta_tick();
    EnableWindow(start,!parent&&!worker&&!server&&pending_worker.empty());
}
HWND control(const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0){
    auto c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return c;
}
LRESULT CALLBACK wndproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    try{
        switch(msg){
        case WM_CREATE:
            window=h;font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            control(L"STATIC",L"CLEAR SKY: COOPERATIVE EDITION  /  0.79.0",0,20,16,500,28);
            control(L"STATIC",L"\u0420\u0435\u0436\u0438\u043c",0,20,60,130,25);
            mode=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,155,55,390,180,MODE);
            for(auto s:{L"\u0421\u043e\u0437\u0434\u0430\u0442\u044c \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u044e",L"\u041f\u0440\u043e\u0434\u043e\u043b\u0436\u0438\u0442\u044c \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u044e",L"\u041f\u043e\u0434\u043a\u043b\u044e\u0447\u0438\u0442\u044c\u0441\u044f \u043f\u043e IP",L"\u041e\u0434\u0438\u043d\u043e\u0447\u043d\u0430\u044f \u0438\u0433\u0440\u0430"})
                SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
            SendMessageW(mode,CB_SETCURSEL,0,0);
            control(L"STATIC",L"\u041a\u0430\u043c\u043f\u0430\u043d\u0438\u044f",0,20,100,130,25);
            campaign=control(L"COMBOBOX",L"",CBS_DROPDOWN|WS_TABSTOP|WS_VSCROLL,155,95,390,200,CAMPAIGN);
            SendMessageW(campaign,CB_LIMITTEXT,32,0);
            control(L"STATIC",L"\u0418\u043c\u044f \u0438\u0433\u0440\u043e\u043a\u0430",0,20,140,130,25);
            player=control(L"EDIT",L"Host",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,155,135,390,28,PLAYER);
            SendMessageW(player,EM_SETLIMITTEXT,48,0);
            control(L"STATIC",L"IPv4 / \u043f\u043e\u0440\u0442 27040",0,20,180,130,25);
            address=control(L"EDIT",L"127.0.0.1",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,155,175,390,28,ADDRESS);
            SendMessageW(address,EM_SETLIMITTEXT,15,0);
            control(L"STATIC",L"\u0418\u0433\u0440\u043e\u043a\u043e\u0432 (1\u20134)",0,20,220,130,25);
            slots=control(L"EDIT",L"4",WS_BORDER|ES_NUMBER|WS_TABSTOP,155,215,70,28,SLOTS);
            SendMessageW(slots,EM_SETLIMITTEXT,1,0);
            start=control(L"BUTTON",L"\u0417\u0430\u043f\u0443\u0441\u0442\u0438\u0442\u044c",BS_DEFPUSHBUTTON|WS_TABSTOP,20,265,255,42,START);
            control(L"BUTTON",L"\u041e\u0431\u043d\u043e\u0432\u0438\u0442\u044c \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u0438",WS_TABSTOP,290,265,255,42,REFRESH);
            status=control(L"STATIC",L"",SS_LEFT,20,322,525,90,STATUS);
            browser_list=control(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|WS_TABSTOP|LBS_NOTIFY|WS_HSCROLL,20,425,525,110,BROWSER_LIST);
            control(L"BUTTON",L"\u0414\u043e\u0431\u0430\u0432\u0438\u0442\u044c IP",WS_TABSTOP,20,542,165,32,BROWSER_ADD);
            control(L"BUTTON",L"\u0423\u0434\u0430\u043b\u0438\u0442\u044c",WS_TABSTOP,200,542,165,32,BROWSER_REMOVE);
            control(L"BUTTON",L"\u041e\u0431\u043d\u043e\u0432\u0438\u0442\u044c \u0441\u0435\u0440\u0432\u0435\u0440\u044b",WS_TABSTOP,380,542,165,32,BROWSER_REFRESH);
            control(L"BUTTON",L"Check connection",WS_TABSTOP,20,582,525,32,BETA_CHECK);
            browser_load();browser_refresh();
            refresh();if(parent)message(L"\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u0437\u0430\u043a\u0440\u044b\u0442\u0438\u044f \u043f\u0440\u0435\u0434\u044b\u0434\u0443\u0449\u0435\u0433\u043e \u044d\u043a\u0437\u0435\u043c\u043f\u043b\u044f\u0440\u0430 \u0438\u0433\u0440\u044b.");
            SetTimer(h,1,200,nullptr);tick();return 0;
        case WM_COMMAND:
            if(LOWORD(wp)==BETA_CHECK)beta_probe(ascii(get(address)));
            else if(LOWORD(wp)==BROWSER_ADD)browser_add();
            else if(LOWORD(wp)==BROWSER_REMOVE)browser_remove();
            else if(LOWORD(wp)==BROWSER_REFRESH)browser_refresh();
            else if(LOWORD(wp)==BROWSER_LIST&&HIWORD(wp)==LBN_SELCHANGE)browser_select();
            else if(LOWORD(wp)==MODE&&HIWORD(wp)==CBN_SELCHANGE){browser_selected.clear();refresh();}
            else if(LOWORD(wp)==CAMPAIGN&&HIWORD(wp)==CBN_SELCHANGE)pick();
            else if(LOWORD(wp)==REFRESH)refresh();
            else if(LOWORD(wp)==START)launch();
            tick();return 0;
        case WM_TIMER:tick();return 0;
        case WM_CLOSE:
            if((running(server)||running(worker))&&MessageBoxW(h,
                L"\u0417\u0430\u043a\u0440\u044b\u0442\u044c \u043e\u043a\u043d\u043e \u043d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438? \u0417\u0430\u043f\u0443\u0449\u0435\u043d\u043d\u044b\u0435 \u0438\u0433\u0440\u0430 \u0438 \u0441\u0435\u0440\u0432\u0435\u0440 \u043f\u0440\u043e\u0434\u043e\u043b\u0436\u0430\u0442 \u0440\u0430\u0431\u043e\u0442\u0443. \u0421\u0435\u0440\u0432\u0435\u0440 \u043c\u043e\u0436\u043d\u043e \u0437\u0430\u043a\u0440\u044b\u0442\u044c \u0432 \u0435\u0433\u043e \u043a\u043e\u043d\u0441\u043e\u043b\u0438.",
                L"CST",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return 0;
            DestroyWindow(h);return 0;
        case WM_DESTROY:KillTimer(h,1);close(parent);close(server);close(worker);
            if(font)DeleteObject(font);PostQuitMessage(0);return 0;
        }
    }catch(...){if(status)message(L"\u041e\u0448\u0438\u0431\u043a\u0430 \u0434\u043e\u0441\u0442\u0443\u043f\u0430 \u043a \u0444\u0430\u0439\u043b\u0430\u043c \u043a\u0430\u043c\u043f\u0430\u043d\u0438\u0438. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 \u043f\u0430\u043f\u043a\u0443 \u0438\u0433\u0440\u044b.");}
    return DefWindowProcW(h,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){
    wchar_t file[32768]{};auto n=GetModuleFileNameW(nullptr,file,32768);if(!n||n>=32768)return 1;
    root=fs::path(file).parent_path().parent_path();
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv)return 1;
    if(argc==2&&std::wstring(argv[1])==L"--native-stop"){
        int result=14;try{result=csce_local_service::stop(root);}catch(...){}
        LocalFree(argv);return result;
    }
    if(argc>=2&&std::wstring(argv[1])==L"--native-room"){
        int result=1;try{result=native_room(argc,argv);}catch(...){pre_output("ERR room_failed");}
        LocalFree(argv);return result;
    }
    if(argc>=2&&std::wstring(argv[1])==L"--native-probe"){
        int result=1;try{result=native_probe(argc,argv);}catch(...){}
        LocalFree(argv);return result;
    }
    if(argc>=2&&(std::wstring(argv[1])==L"--native-check"||std::wstring(argv[1])==L"--native-launch")){
        int result=1;try{result=native_handoff(argc,argv);}catch(...){}
        const bool launch=std::wstring(argv[1])==L"--native-launch";
        LocalFree(argv);
        if(launch&&result)MessageBoxW(nullptr,L"Cooperative restart failed. Check campaign and server console.",L"CST",MB_OK|MB_ICONERROR);
        return result;
    }
    if(argc==2&&std::wstring(argv[1])==L"--self-test"){LocalFree(argv);csce_coop_menu::Plan p;
        return csce_coop_menu::plan(Mode::Create,"127.0.0.1","Host","story_01",4,p)?0:1;}
    if(argc==3&&std::wstring(argv[1])==L"--parent"){
        const std::wstring pid=argv[2];LocalFree(argv);
        if(pid.empty()||pid.size()>10||pid.find_first_not_of(L"0123456789")!=std::wstring::npos)return 1;
        unsigned long long parsed=0;try{parsed=std::stoull(pid);}catch(...){return 1;}
        if(!parsed||parsed>0xffffffffULL)return 1;
        parent=OpenProcess(SYNCHRONIZE,FALSE,static_cast<DWORD>(parsed));
        if(!parent&&GetLastError()!=ERROR_INVALID_PARAMETER)return 1;
    }else if(argc==1)LocalFree(argv);
    else{LocalFree(argv);return 1;}
    HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\CST_Cooperative_Menu_038");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
        close(mutex);close(parent);MessageBoxW(nullptr,L"Cooperative setup is already open.",L"CST",MB_OK);return 1;
    }
    WNDCLASSW c{};c.lpfnWndProc=wndproc;c.hInstance=inst;c.lpszClassName=L"CSTCooperativeMenu038";
    c.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassW(&c)){close(parent);close(mutex);return 1;}
    HWND h=CreateWindowW(c.lpszClassName,L"Clear Sky: Cooperative Edition \u2014 \u041a\u043e\u043e\u043f\u0435\u0440\u0430\u0442\u0438\u0432",WS_OVERLAPPED|WS_CAPTION|
        WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,590,680,nullptr,nullptr,inst,nullptr);
    if(!h){close(parent);close(mutex);return 1;}
    ShowWindow(h,show);UpdateWindow(h);
    MSG m{};while(GetMessageW(&m,nullptr,0,0)>0)if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    close(mutex);return static_cast<int>(m.wParam);
}
