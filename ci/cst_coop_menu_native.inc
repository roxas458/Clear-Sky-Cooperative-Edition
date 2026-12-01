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
        const auto exe=std::filesystem::path(std::wstring(path.data(),n)).parent_path()/L"cst_coop_menu.exe";
        if(!std::filesystem::is_regular_file(exe))return nullptr;
        auto command=L"\""+exe.wstring()+L"\" "+std::wstring(args.begin(),args.end());
        const auto root=exe.parent_path().parent_path();
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi))return nullptr;
        CloseHandle(pi.hThread);return pi.hProcess;
    }catch(...){return nullptr;}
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
