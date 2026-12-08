// Stand-in engine for Windows transition regression; never installed in the game.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>

int wmain(){
    namespace fs=std::filesystem;
    wchar_t event_name[128]={};
    const DWORD n=GetEnvironmentVariableW(L"CST_NATIVE_RETURN_EVENT",event_name,128);
    const auto command=std::wstring(GetCommandLineW());
    wchar_t leaked_stage[128]={};
    if(GetEnvironmentVariableW(L"CST_NATIVE_STAGE",leaked_stage,128))return 20;
    wchar_t staged[2]={},managed[2]={},role[32]={};
    const bool expect_runtime=GetEnvironmentVariableW(L"TRANSITION_TEST_STAGE",staged,2)==1&&staged[0]==L'1';
    const DWORD has_runtime=GetEnvironmentVariableW(L"CST_RUNTIME_MANAGED",managed,2);
    const DWORD has_role=GetEnvironmentVariableW(L"CST_RUNTIME_PROFILE",role,32);
    if(expect_runtime){
        if(has_runtime!=1||managed[0]!=L'1'||!has_role||has_role>=32||std::wstring(role)!=L"lan_host")return 26;
    }else if(has_runtime||has_role)return 27;
    wchar_t boot[128]={};
    const DWORD boot_size=GetEnvironmentVariableW(L"CST_BOOT_PLAN",boot,128);
    wchar_t fresh[4]={},expect_fresh[4]={};
    const DWORD has_fresh=GetEnvironmentVariableW(L"CST_BOOT_NEW",fresh,4);
    const bool expect_new=GetEnvironmentVariableW(L"TRANSITION_TEST_NEW",expect_fresh,4)==1&&expect_fresh[0]==L'1';
    if(expect_new){if(!expect_runtime||has_fresh!=1||fresh[0]!=L'1')return 37;}
    else if(has_fresh)return 38;
    wchar_t transfer[2]={},selected[64]={},spool[4]={};
    const bool expect_transfer=GetEnvironmentVariableW(L"TRANSITION_TEST_TRANSFER",transfer,2)==1&&transfer[0]==L'1';
    const DWORD selected_size=GetEnvironmentVariableW(L"CST_BOOT_FILE",selected,64);
    if(GetEnvironmentVariableW(L"CST_BOOT_SPOOL",spool,4))return 35;
    if(expect_runtime){
        if(!boot_size||boot_size>=128)return 28;
        if(expect_transfer){
            if(std::wstring(boot).rfind(L"BOOT1 fixture 1 ",0)!=0||
               !selected_size||selected_size>=64||std::wstring(selected).rfind(L"cst_team_",0)!=0||
               !fs::is_regular_file(fs::path(L"cst_profiles\\lan_host\\savedgames")/(std::wstring(selected)+L".sav")))return 36;
        }else if(std::wstring(boot)!=L"BOOT1 fixture 0 0 0"||selected_size)return 28;
    }else if(boot_size||selected_size)return 29;
    if(n&&n<128){
        if(command.find(L"-fsltx cst_lan_host.ltx")==std::wstring::npos)return 21;
        if(!fs::is_regular_file("cst_lan_host.ltx"))return 22;
        std::ofstream("coop.marker")<<"isolated";
        wchar_t mode[32]={};GetEnvironmentVariableW(L"TRANSITION_TEST_MODE",mode,32);
        if(std::wstring(mode)==L"quit")return 0;
        HANDLE event=OpenEventW(EVENT_MODIFY_STATE,FALSE,event_name);
        if(!event)return 23;
        const bool ok=SetEvent(event)!=FALSE;CloseHandle(event);
        if(!ok)return 24;
        return std::wstring(mode)==L"crash"?25:0;
    }
    // Normal mode must use original FS configuration and zero CST variables.
    if(command.find(L"-fsltx")!=std::wstring::npos)return 31;
    auto* block=GetEnvironmentStringsW();
    if(!block)return 32;
    bool clean=true;
    for(auto* p=block;*p;p+=wcslen(p)+1)
        if(_wcsnicmp(p,L"CST_",4)==0)clean=false;
    FreeEnvironmentStringsW(block);
    if(!clean)return 33;
    HANDLE old=CreateFileW(L"cst_profiles\\lan_host\\launch.lock",GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(old==INVALID_HANDLE_VALUE)return 34;
    CloseHandle(old);
    std::ofstream("solo.marker")<<"original";
    return 0;
}
