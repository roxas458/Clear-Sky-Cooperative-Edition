// CST 0.10.3 Windows launcher: explicit child environment, independent local test profiles.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <fcntl.h>
#include <io.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include <sstream>
#include "csce_transition_gate.hpp"
#include "csce_profile_fs.hpp"
#include "csce_boot_transfer_win.hpp"
namespace fs=std::filesystem;
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE) CloseHandle(value);}
};
static std::string read(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("Не удалось прочитать fsgame.ltx");
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
static void write(const fs::path& path,const std::string& value) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out || !(out<<value) || !(out.flush())) throw std::runtime_error("Не удалось записать файл профиля");
}
static std::string trim(std::string s) {
    auto first=s.find_first_not_of(" \t\r");
    if(first==std::string::npos) return {};
    return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}
static std::string profile_config(const std::string& input,const std::string& role) {
    if(role!="host" && role!="guest" && role!="lan_host" && role!="lan_guest") throw std::runtime_error("Неизвестная роль игрока");
    std::string output;
    size_t pos=0, matches=0;
    while(pos<input.size()) {
        auto end=input.find('\n',pos);
        auto count=end==std::string::npos?input.size()-pos:end-pos;
        auto line=input.substr(pos,count);
        auto eq=line.find('=');
        if(eq!=std::string::npos && trim(line.substr(0,eq))=="$app_data_root$") {
            ++matches;
            // Keep the remaining FS aliases unchanged. Root alias is defined by OpenXRay before reading the LTX.
            line="$app_data_root$ = true| false| $fs_root$| cst_profiles\\"+role+"\\";
            if(count && input[pos+count-1]=='\r') line+='\r';
        }
        output+=line;
        if(end!=std::string::npos) output+='\n';
        pos=end==std::string::npos?input.size():end+1;
    }
    if(matches!=1) throw std::runtime_error("В fsgame.ltx нужна одна строка $app_data_root$");
    return output;
}
static void setvar(const wchar_t* key,const wchar_t* value) {
    if(!SetEnvironmentVariableW(key,value)) throw std::runtime_error("Не удалось задать параметры запуска");
}
static fs::path root_path() {
    std::vector<wchar_t> path(32768);
    auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n || n>=path.size()) throw std::runtime_error("Не удалось определить путь к лаунчеру");
    return fs::path(std::wstring(path.data(),n)).parent_path().parent_path();
}
static bool ipv4(const std::wstring& s) {
    std::wistringstream in(s);
    std::wstring part; int count=0;
    while(std::getline(in,part,L'.')) {
        if(part.empty()||part.size()>3||part.find_first_not_of(L"0123456789")!=std::wstring::npos||std::stoi(part)>255) return false;
        ++count;
    }
    return count==4 && !s.empty() && s.back()!=L'.';
}
static int selftest() {
    const std::string original="; test\r\n$app_data_root$ = true| false| C:\\old\\\r\n$logs$ = true| false| $app_data_root$| logs\\\r\n";
    auto a=profile_config(original,"host"), b=profile_config(original,"guest");
    if(a==b || a.find("$fs_root$| cst_profiles\\host\\\r\n")==std::string::npos ||
       b.find("$fs_root$| cst_profiles\\guest\\\r\n")==std::string::npos ||
       a.find("$logs$ = true| false| $app_data_root$| logs\\\r\n")==std::string::npos ||
       a.find("C:\\old")!=std::string::npos || !ipv4(L"127.0.0.1") || ipv4(L"256.0.0.1") || ipv4(L"1.2.3.4.")) return 1;
    try{profile_config(original+original,"host");return 2;}catch(const std::runtime_error&){}
    try{profile_config("no root","host");return 3;}catch(const std::runtime_error&){}
    std::cout<<"PASS: isolated FS profiles, alias preservation, duplicate/missing root rejection, IP validation\n";
    return 0;
}
int wmain(int argc,wchar_t** argv) {
    try {
        if(argc==2 && std::wstring(argv[1])==L"--self-test") return selftest();
        SetConsoleOutputCP(CP_UTF8);
        _setmode(_fileno(stdout),_O_U8TEXT);
        if(argc<2) throw std::runtime_error("Запуск: cst_launcher host|guest [IP] [--local] [--visual] [--prepare] [--world] [--living] [--inventory]");
        const bool single=argc==2&&std::wstring(argv[1])==L"--single";
        std::wstring role=single?L"guest":argv[1], ip=L"127.0.0.1", player;
        if(role!=L"host"&&role!=L"guest") throw std::runtime_error("Неизвестная роль игрока");
        bool host=role==L"host", local=false, visual=false, prepare=false, specified_ip=false, world=false, living=false, inventory_lab=false, interactions=false, doors=false, no_world=false, native_npc=false,host_idle=false,health_sync=false,life_sync=false,busy_sync=false,zone_reconcile=false,entity_replication=false;
        bool party_travel=false, isolated_lan=false;
        for(int i=2;i<argc;++i) {
            std::wstring arg=argv[i];
            if(arg.empty()) continue;
            if(arg==L"--isolated-lan") isolated_lan=true;
            else if(arg==L"--party-travel") party_travel=true;
            else if(arg==L"--local") local=true;
            else if(arg==L"--visual"||arg==L"visual") visual=true;
            else if(arg==L"--prepare") prepare=true;
            else if(arg==L"--world") world=true;
            else if(arg==L"--living") {world=true;living=true;}
            else if(arg==L"--inventory") {world=true;inventory_lab=true;}
            else if(arg==L"--name"&&i+1<argc) player=argv[++i];
            else if(arg==L"--interactions") interactions=true;
            else if(arg==L"--doors") {interactions=true;doors=true;}
            else if(arg==L"--no-world") no_world=true;
            else if(arg==L"--native-npc") native_npc=true;
            else if(arg==L"--host-idle") {native_npc=true;host_idle=true;}
            else if(arg==L"--npc-health") {native_npc=true;health_sync=true;}
            else if(arg==L"--npc-life") {native_npc=true;life_sync=true;}
            else if(arg==L"--npc-busy") {native_npc=true;busy_sync=true;}
            else if(arg==L"--zone-reconcile") zone_reconcile=true;
            else if(arg==L"--entity-replication") entity_replication=true;
            else if(!specified_ip && ipv4(arg)) { ip=arg; specified_ip=true; }
            else throw std::runtime_error("Неизвестный параметр или неверный IPv4-адрес");
        }
        if(player.empty())player=host?L"Host":L"Guest";
        if(player.size()>48||player.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::wstring::npos)
            throw std::runtime_error("Недопустимый позывной");
        if(no_world)world=false;
        if(isolated_lan&&(local||single))
            throw std::runtime_error("LAN и локальные профили несовместимы");
        if(native_npc)living=false; // native reconciliation and visual clones conflict
        if(zone_reconcile&&!local&&!isolated_lan)throw std::runtime_error("Для коррекции A-Life нужны отдельные локальные профили");
        if(native_npc&&!local&&!isolated_lan)throw std::runtime_error("Для синхронизации NPC нужны отдельные локальные профили");
        if(interactions&&!local&&!isolated_lan)throw std::runtime_error("Для проверки взаимодействий нужны отдельные локальные профили");
        if(local && ip!=L"127.0.0.1") throw std::runtime_error("Для локального теста нужен адрес 127.0.0.1");
        if(world && !local && !isolated_lan) throw std::runtime_error("Для --world нужны отдельные локальные профили");
        if(prepare && !local && !isolated_lan) throw std::runtime_error("Для --prepare нужен параметр --local");
        const auto root=root_path();
        auto exe=root/L"bin"/L"xrEngine.exe";
        if(!fs::is_regular_file(exe)||!fs::is_regular_file(root/L"bin"/L"csce_bridge.dll")||!fs::is_regular_file(root/L"fsgame.ltx"))
            throw std::runtime_error("Проверьте установку CST, папку bin и файл fsgame.ltx в корне игры");
        std::wstring args;
        // Hold one lock per profile during the entire process lifetime. The normal profile cannot run twice through this launcher.
        const std::wstring profile_role=isolated_lan?std::wstring(L"lan_")+role:role;
        auto lock_dir=root/L"cst_profiles"/((local||isolated_lan)?profile_role:L"normal");
        if(GetEnvironmentVariableW(L"CST_NATIVE_STAGE",nullptr,0)){
            if(!isolated_lan||single)throw std::runtime_error("Invalid staged profile");
            const auto checked_role=host?csce_profile::Role::LanHost:csce_profile::Role::LanGuest;
            if(!csce_profile::preflight_layout(root,checked_role)||
               !csce_profile::isolated_ltx(profile_config(read(root/L"fsgame.ltx"),csce_profile::name(checked_role)),checked_role))
                throw std::runtime_error("Unsafe staged profile layout");
        }
        fs::create_directories(lock_dir);
        Handle lock(CreateFileW((lock_dir/L"launch.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(lock.value==INVALID_HANDLE_VALUE) throw std::runtime_error("Профиль занят или недоступен для записи");
        if(local||isolated_lan) {
            auto profile=lock_dir;
            fs::create_directories(profile/L"savedgames");
            fs::create_directories(profile/L"logs");
            fs::create_directories(profile/L"screenshots");
            auto filename=std::wstring(L"cst_")+profile_role+L".ltx";
            write(root/filename,profile_config(read(root/L"fsgame.ltx"),isolated_lan?(host?"lan_host":"lan_guest"):(host?"host":"guest")));
            if(!fs::exists(profile/L"user.ltx")) write(profile/L"user.ltx","renderer renderer_r2\r\nvid_mode 800x600\r\nvid_window_mode st_opt_windowed\r\n");
            args=L" -fsltx "+filename;
            std::wcout<<L"[CSCE] Отдельный профиль: "<<profile.wstring()<<std::endl;
        }
        if(prepare) return 0;
        csce_transition::WorkerGate stage;
        if(!stage.open()||(stage.active&&(!isolated_lan||single)))
            throw std::runtime_error("Invalid native transition reservation");
        wchar_t native_marker[2]={};
        const bool supervised=isolated_lan&&!single&&
            GetEnvironmentVariableW(L"CST_NATIVE_TRANSITION",native_marker,2)==1&&native_marker[0]==L'1';
        if(stage.active&&!supervised)throw std::runtime_error("Native stage requires a supervised isolated profile");
        if(!stage.active){SetEnvironmentVariableW(L"CST_BOOT_PLAN",nullptr);SetEnvironmentVariableW(L"CST_BOOT_NEW",nullptr);}
        SetEnvironmentVariableW(L"CST_BOOT_FILE",nullptr);
        std::wstring return_name;
        if(supervised)return_name=L"Local\\CST.Return."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
        Handle return_event(supervised?CreateEventW(nullptr,TRUE,FALSE,return_name.c_str()):nullptr);
        if(supervised&&(!return_event.value||GetLastError()==ERROR_ALREADY_EXISTS))
            throw std::runtime_error("Cannot initialize native return event");
        SetEnvironmentVariableW(L"CST_NATIVE_RETURN_EVENT",nullptr);
        if(supervised)setvar(L"CST_NATIVE_RETURN_EVENT",return_name.c_str());
        SetEnvironmentVariableW(L"CST_RUNTIME_PROFILE",nullptr);
        SetEnvironmentVariableW(L"CST_RUNTIME_MANAGED",nullptr);
        if(stage.active){
            const auto checked_role=host?csce_profile::Role::LanHost:csce_profile::Role::LanGuest;
            const auto config_file=root/(std::wstring(L"cst_")+profile_role+L".ltx");
            if(!csce_profile::isolated_ltx(read(config_file),checked_role))
                throw std::runtime_error("Unsafe isolated profile aliases");
            csce_profile::NativePaths checked_paths;
            if(!csce_profile::isolated_directories(root,checked_role,checked_paths))
                throw std::runtime_error("Unsafe or missing isolated profile directories");
            setvar(L"CST_RUNTIME_PROFILE",profile_role.c_str());
            setvar(L"CST_RUNTIME_MANAGED",L"1");
        }
        // The isolated LAN switch changes the filesystem profile, not the
        // destination. --local alone still requires loopback.
        if(!single){
        setvar(L"CST_PARTY_TRAVEL",party_travel?L"1":L"0");
        if(entity_replication&&(!isolated_lan||host||!native_npc||!zone_reconcile))
            throw std::runtime_error("Entity replication requires an isolated LAN guest with native NPC sync");
        setvar(L"CST_ENTITY_REPLICATION",entity_replication?L"1":L"0");
        setvar(L"CST_ZONE_RECONCILE",zone_reconcile&&!host?L"1":L"0");
        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");
        setvar(L"CST_HOST_IDLE",host_idle&&!host?L"1":L"0");setvar(L"CST_NPC_HEALTH",health_sync&&!host?L"1":L"0");
        setvar(L"CST_NPC_LIFE",life_sync&&!host?L"1":L"0");setvar(L"CST_NPC_BUSY",busy_sync&&!host?L"1":L"0");
        setvar(L"CST_INTERACTIONS",interactions?L"1":L"0");setvar(L"CST_DOOR_SYNC",doors?L"1":L"0");
        setvar(L"CST_IP",ip.c_str()); setvar(L"CST_PORT",L"27040");
        setvar(L"CST_NAME",player.c_str());
        setvar(L"CST_ALIFE_CAPTURE",host?L"1":L"0"); setvar(L"CST_WORLD_DIAGNOSTICS",L"1");
        setvar(L"CST_VISUALS",visual?L"1":L"0"); setvar(L"CST_LABELS",visual?L"1":L"0");
        setvar(L"CST_SYNC_CLOCK",world?L"1":L"0");setvar(L"CST_SYNC_WEATHER",world?L"1":L"0");
        setvar(L"CST_SHARED_INVENTORY",inventory_lab?L"1":L"0");setvar(L"CST_NET_OPT",L"1");setvar(L"CST_HUD",L"1"); setvar(L"CST_NPC_VISUALS",living&&!host?L"1":L"0"); setvar(L"CST_ANIMATIONS",visual?L"1":L"0");
        // Cooperative participants use the same stock actor appearance.
        // Host/guest is an authority role, not a cosmetic selection.
        setvar(L"CST_OUTFIT",L"0");
        setvar(L"CST_MODEL_0",L"actors\\stalker_neutral\\stalker_neutral_1.ogf");
        setvar(L"CST_MODEL_1",L"actors\\stalker_nebo\\stalker_nebo_1.ogf");
        }else{
            // The original data profile is locked; remove inherited CST variables before game start.
            auto* block=GetEnvironmentStringsW();
            if(!block)throw std::runtime_error("Не удалось прочитать параметры запуска");
            std::vector<std::wstring> keys;
            for(auto* p=block;*p;p+=wcslen(p)+1){std::wstring v(p);auto eq=v.find(L'=');
                if(eq!=std::wstring::npos&&v.size()>4&&_wcsnicmp(v.c_str(),L"CST_",4)==0)keys.push_back(v.substr(0,eq));}
            FreeEnvironmentStringsW(block);
            for(const auto& key:keys)SetEnvironmentVariableW(key.c_str(),nullptr);
        }
        std::wstring command=L"\""+exe.wstring()+L"\""+args;
        if(stage.active){
            wchar_t raw[128]={},source[32768]={};
            const DWORD n=GetEnvironmentVariableW(L"CST_BOOT_PLAN",raw,128);
            const DWORD m=GetEnvironmentVariableW(L"CST_BOOT_SPOOL",source,32768);
            wchar_t new_marker[4]={};
            const DWORD fresh=GetEnvironmentVariableW(L"CST_BOOT_NEW",new_marker,4);
            if(fresh>=4)throw std::runtime_error("Invalid new campaign marker");
            SetEnvironmentVariableW(L"CST_BOOT_SPOOL",nullptr);
            if(n){
                csce_boot::Plan plan;
                if(n>=128||!csce_boot::decode(std::string(raw,raw+n),plan))
                    throw std::runtime_error("Invalid campaign boot plan");
                const auto action=csce_boot::start_action(plan,std::string(new_marker,new_marker+fresh),host);
                if(action==csce_boot::StartAction::Refuse)throw std::runtime_error("Invalid campaign startup action");
                if(plan.revision){
                    csce_profile::NativePaths paths;
                    std::string name;
                    const auto checked_role=host?csce_profile::Role::LanHost:csce_profile::Role::LanGuest;
                    if(!m||m>=32768||!csce_profile::isolated_directories(root,checked_role,paths)||
                       !csce_boot::install(paths[1],plan,std::filesystem::path(source),name))
                        throw std::runtime_error("Checkpoint installation failed");
                    const std::wstring selected(name.begin(),name.end());
                    setvar(L"CST_BOOT_FILE",selected.c_str());
                }else if(m)throw std::runtime_error("Unexpected checkpoint payload");
            }else if(m||fresh)throw std::runtime_error("Missing campaign boot plan");
        }else SetEnvironmentVariableW(L"CST_BOOT_SPOOL",nullptr);
        if(!stage.wait()){
            std::cerr<<"[CSCE] Native transition failed: wait result "<<stage.wait_result
                     <<" (0=cancelled, 258=timeout, 4294967295=wait failed)"<<std::endl;return 1;
        }
        STARTUPINFOW startup{}; startup.cb=sizeof(startup);
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,root.c_str(),&startup,&pi)) {
            const auto error=GetLastError();
            std::wcerr<<L"Ошибка запуска Windows "<<error<<std::endl;
            if(error==ERROR_ELEVATION_REQUIRED)std::cerr<<"Движок запрашивает права администратора. Проверьте настройки совместимости исполняемого файла."<<std::endl;
            return 1;
        }
        Handle process(pi.hProcess), thread(pi.hThread);
        std::wcout<<L"[CSCE 0.79.0] "<<(host?L"Host":L"Guest")<<L" -> "<<ip<<L":27040 | PID "<<pi.dwProcessId<<L" | модели игроков="<<visual<<std::endl;
        if(WaitForSingleObject(process.value,INFINITE)!=WAIT_OBJECT_0) return 1;
        DWORD code=1; if(!GetExitCodeProcess(process.value,&code)) return 1;
        if(supervised&&code==0&&WaitForSingleObject(return_event.value,0)==WAIT_OBJECT_0){
            // The previous engine has fully exited. A new single-player worker
            // acquires the normal-profile lock and scrubs inherited CST_ variables.
            CloseHandle(lock.value);lock.value=INVALID_HANDLE_VALUE;
            const auto next=root/L"bin"/L"csce_launcher.exe";
            auto command=L"\""+next.wstring()+L"\" --single";
            STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
            if(!CreateProcessW(next.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)){
                std::cerr<<"[CSCE] Return to main menu failed"<<std::endl;return 1;
            }
            Handle child(pi.hProcess),child_thread(pi.hThread);
            if(WaitForSingleObject(child.value,INFINITE)!=WAIT_OBJECT_0)return 1;
            DWORD result=1;if(!GetExitCodeProcess(child.value,&result))return 1;
            if(result)std::cerr<<"[CSCE] Original-profile worker exited with code "<<result<<std::endl;
            return static_cast<int>(result);
        }
        return static_cast<int>(code);
    } catch(const std::exception& e){std::cerr<<"[CSCE] "<<e.what()<<std::endl;return 1;}
}
