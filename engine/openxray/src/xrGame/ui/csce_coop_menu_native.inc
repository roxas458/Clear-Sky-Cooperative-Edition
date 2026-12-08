// Included from UIMMShniaga.cpp after engine headers.
// The game owns all interaction; the helper is invoked without a setup window.
#ifdef _WIN32
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include "xrEngine/XR_IOConsole.h"
#include "xrEngine/xr_input.h"

static HANDLE cst_native_process(const std::string& args){
    try{
        std::vector<wchar_t> path(32768);
        const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if(!n||n>=path.size())return nullptr;
        const auto exe=std::filesystem::path(std::wstring(path.data(),n)).parent_path()/L"csce_coop_menu.exe";
        if(!std::filesystem::is_regular_file(exe))return nullptr;
        auto command=L"\""+exe.wstring()+L"\" "+std::wstring(args.begin(),args.end());
        const auto root=exe.parent_path().parent_path();
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi))return nullptr;
        CloseHandle(pi.hThread);return pi.hProcess;
    }catch(...){return nullptr;}
}
static HANDLE cst_native_probe_process(const std::vector<std::string>& ips,HANDLE& read_pipe){
    read_pipe=nullptr;if(ips.empty()||ips.size()>8)return nullptr;
    HANDLE read=nullptr,write=nullptr,nul=INVALID_HANDLE_VALUE;
    auto cleanup=[&](){if(read)CloseHandle(read);if(write)CloseHandle(write);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);};
    try{
        std::vector<wchar_t> path(32768);
        const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if(!n||n>=path.size())return nullptr;
        const auto exe=std::filesystem::path(std::wstring(path.data(),n)).parent_path()/L"csce_coop_menu.exe";
        if(!std::filesystem::is_regular_file(exe))return nullptr;
        auto cmd=L"\""+exe.wstring()+L"\" --native-probe";
        for(const auto& ip:ips){if(!csce_native::ipv4(ip))return nullptr;cmd+=L" "+std::wstring(ip.begin(),ip.end());}
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        if(!CreatePipe(&read,&write,&sa,8192)||!SetHandleInformation(read,HANDLE_FLAG_INHERIT,0)){cleanup();return nullptr;}
        nul=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(nul==INVALID_HANDLE_VALUE){cleanup();return nullptr;}
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
        si.wShowWindow=SW_HIDE;si.hStdInput=nul;si.hStdOutput=write;si.hStdError=write;
        PROCESS_INFORMATION pi{};
        const auto root=exe.parent_path().parent_path();
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)){cleanup();return nullptr;}
        CloseHandle(pi.hThread);read_pipe=read;read=nullptr;cleanup();return pi.hProcess;
    }catch(...){cleanup();return nullptr;}
}
static const char* cst_native_error(DWORD code){
    switch(code){
    case 0:return "Ready - compatible";
    case 2:return "Invalid name, IP or campaign";
    case 3:return "Campaign already exists";
    case 4:return "Campaign missing or damaged";
    case 5:return "Server unavailable";
    case 6:return "Invalid server protocol";
    case 7:return "Server version mismatch";
    case 8:return "Server full";
    case 9:return "Server storage error";
    case 10:return "Missing game files";
    case 11:return "Server stop accepted";
    case 12:return "Server busy - leave session first";
    case 13:return "No managed local server";
    case 14:return "Local server control timed out";
    default:return "Cooperative check failed";
    }
}
static char cst_native_key(int key){
    if(key>=SDL_SCANCODE_A&&key<=SDL_SCANCODE_Z)return static_cast<char>('a'+key-SDL_SCANCODE_A);
    if(key>=SDL_SCANCODE_1&&key<=SDL_SCANCODE_9)return static_cast<char>('1'+key-SDL_SCANCODE_1);
    if(key==SDL_SCANCODE_0||key==SDL_SCANCODE_KP_0)return '0';
    if(key>=SDL_SCANCODE_KP_1&&key<=SDL_SCANCODE_KP_9)return static_cast<char>('1'+key-SDL_SCANCODE_KP_1);
    if(key==SDL_SCANCODE_PERIOD||key==SDL_SCANCODE_KP_PERIOD)return '.';
    if(key==SDL_SCANCODE_MINUS||key==SDL_SCANCODE_KP_MINUS)
        return (pInput&&(pInput->iGetAsyncKeyState(SDL_SCANCODE_LSHIFT)||pInput->iGetAsyncKeyState(SDL_SCANCODE_RSHIFT)))?'_':'-';
    return 0;
}
#endif
