// CST 0.10.3 Windows launcher: explicit child environment, independent local test profiles.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include <sstream>
namespace fs=std::filesystem;
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE) CloseHandle(value);}
};
static std::string read(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot read fsgame.ltx");
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
static void write(const fs::path& path,const std::string& value) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out || !(out<<value) || !(out.flush())) throw std::runtime_error("Cannot write profile file");
}
static std::string trim(std::string s) {
    auto first=s.find_first_not_of(" \t\r");
    if(first==std::string::npos) return {};
    return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}
static std::string profile_config(const std::string& input,const std::string& role) {
    if(role!="host" && role!="guest") throw std::runtime_error("Invalid role");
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
    if(matches!=1) throw std::runtime_error("Expected exactly one $app_data_root$ in fsgame.ltx; original untouched");
    return output;
}
static void setvar(const wchar_t* key,const wchar_t* value) {
    if(!SetEnvironmentVariableW(key,value)) throw std::runtime_error("Cannot set child environment");
}
static fs::path root_path() {
    std::vector<wchar_t> path(32768);
    auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n || n>=path.size()) throw std::runtime_error("Cannot locate launcher");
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
        if(argc<2) throw std::runtime_error("Usage: cst_launcher host|guest [IP] [--local] [--visual] [--prepare]");
        std::wstring role=argv[1], ip=L"127.0.0.1";
        if(role!=L"host"&&role!=L"guest") throw std::runtime_error("Invalid role");
        bool host=role==L"host", local=false, visual=false, prepare=false, specified_ip=false;
        for(int i=2;i<argc;++i) {
            std::wstring arg=argv[i];
            if(arg.empty()) continue;
            if(arg==L"--local") local=true;
            else if(arg==L"--visual"||arg==L"visual") visual=true;
            else if(arg==L"--prepare") prepare=true;
            else if(!specified_ip && ipv4(arg)) { ip=arg; specified_ip=true; }
            else throw std::runtime_error("Unknown argument or invalid IPv4 address");
        }
        if(local && ip!=L"127.0.0.1") throw std::runtime_error("Local test must use loopback");
        if(prepare && !local) throw std::runtime_error("--prepare requires --local");
        const auto root=root_path();
        auto exe=root/L"bin"/L"xrEngine.exe";
        if(!fs::is_regular_file(exe)||!fs::is_regular_file(root/L"bin"/L"cst_bridge.dll")||!fs::is_regular_file(root/L"fsgame.ltx"))
            throw std::runtime_error("Install launcher inside the game bin directory with the CST binaries and fsgame.ltx");
        std::wstring args;
        // Hold one lock per profile during the entire process lifetime. The normal profile cannot run twice through this launcher.
        auto lock_dir=root/L"cst_profiles"/(local?role:L"normal");
        fs::create_directories(lock_dir);
        Handle lock(CreateFileW((lock_dir/L"launch.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(lock.value==INVALID_HANDLE_VALUE) throw std::runtime_error("Profile already in use or not writable");
        if(local) {
            auto profile=lock_dir;
            fs::create_directories(profile/L"savedgames");
            fs::create_directories(profile/L"logs");
            fs::create_directories(profile/L"screenshots");
            auto filename=std::wstring(L"cst_")+role+L".ltx";
            write(root/filename,profile_config(read(root/L"fsgame.ltx"),host?"host":"guest"));
            if(!fs::exists(profile/L"user.ltx")) write(profile/L"user.ltx","renderer renderer_r2\r\nvid_mode 800x600\r\nvid_window_mode st_opt_windowed\r\n");
            args=L" -fsltx "+filename;
            std::wcout<<L"[CST] isolated profile: "<<profile.wstring()<<std::endl;
        }
        if(prepare) return 0;
        setvar(L"CST_IP",ip.c_str()); setvar(L"CST_PORT",L"27040");
        setvar(L"CST_NAME",host?L"Host":L"Guest");
        setvar(L"CST_ALIFE_CAPTURE",host?L"1":L"0"); setvar(L"CST_WORLD_DIAGNOSTICS",L"1");
        setvar(L"CST_VISUALS",visual?L"1":L"0"); setvar(L"CST_LABELS",visual?L"1":L"0");
        setvar(L"CST_HUD",L"1"); setvar(L"CST_NPC_VISUALS",L"0"); setvar(L"CST_ANIMATIONS",L"0");
        // Cooperative participants use the same stock actor appearance.
        // Host/guest is an authority role, not a cosmetic selection.
        setvar(L"CST_OUTFIT",L"0");
        setvar(L"CST_MODEL_0",L"actors\\stalker_neutral\\stalker_neutral_1.ogf");
        setvar(L"CST_MODEL_1",L"actors\\stalker_nebo\\stalker_nebo_1.ogf");
        std::wstring command=L"\""+exe.wstring()+L"\""+args;
        STARTUPINFOW startup{}; startup.cb=sizeof(startup);
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,root.c_str(),&startup,&pi)) {
            std::wcerr<<L"CreateProcess failed, Win32 error "<<GetLastError()<<std::endl;
            return 1;
        }
        Handle process(pi.hProcess), thread(pi.hThread);
        std::wcout<<L"[CST 0.10.3] "<<(host?L"Host":L"Guest")<<L" -> "<<ip<<L":27040 | PID "<<pi.dwProcessId<<L" | visuals="<<visual<<std::endl;
        if(WaitForSingleObject(process.value,INFINITE)!=WAIT_OBJECT_0) return 1;
        DWORD code=1; if(!GetExitCodeProcess(process.value,&code)) return 1;
        return static_cast<int>(code);
    } catch(const std::exception& e){std::cerr<<"[CST] "<<e.what()<<std::endl;return 1;}
}
