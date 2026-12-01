// Included from UIMMShniaga.cpp after the engine headers.
// Windows-only handoff. No replacement XML, texture or Lua dependency.
#ifdef _WIN32
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include "xrEngine/XR_IOConsole.h"
static void cst_open_cooperative_menu(){
    if(g_pGameLevel||GEnv.isDedicatedServer)return;
    try{
        std::vector<wchar_t> path(32768);
        const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if(!n||n>=path.size())return;
        const auto exe=std::filesystem::path(std::wstring(path.data(),n)).parent_path()/L"cst_coop_menu.exe";
        if(!std::filesystem::is_regular_file(exe)){
            MessageBoxW(nullptr,L"Missing bin/cst_coop_menu.exe. Install the matching CST package.",L"Clear Sky Together",MB_OK|MB_ICONERROR);return;
        }
        if(MessageBoxW(nullptr,L"Open Cooperative setup? The current main menu will close so the game can restart with the selected isolated profile.",
            L"Clear Sky Together",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
        auto command=L"\""+exe.wstring()+L"\" --parent "+std::to_wstring(GetCurrentProcessId());
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        const auto root=exe.parent_path().parent_path();
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,root.c_str(),&si,&pi)){
            MessageBoxW(nullptr,L"Cannot open Cooperative setup. Use CST_LAUNCHER.exe instead.",L"Clear Sky Together",MB_OK|MB_ICONERROR);return;
        }
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        Console->Execute("quit");
    }catch(...){Msg("[CST Cooperative] Could not open setup");}
}
#endif
