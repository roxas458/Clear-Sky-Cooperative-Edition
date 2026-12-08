// Start only the fixed CST console helpers without a desktop console.
// Keep diagnostics and explicitly inherit only the three standard handles;
// the lobby's private IPC pipes must never reach the server or game worker.
static HANDLE cst_native_spawn_service(const wchar_t* binary,const std::wstring& args){
    if(std::wstring(binary)!=L"csce_server.exe"&&std::wstring(binary)!=L"csce_launcher.exe")return nullptr;
    const auto exe=root/L"bin"/binary;
    if(!fs::is_regular_file(exe))return nullptr;
    const auto dir=root/L"cst_profiles"/L"service_logs";
    std::error_code ec;fs::create_directories(dir,ec);if(ec)return nullptr;
    const auto log=dir/(std::wstring(binary)+L"."+std::to_wstring(GetCurrentProcessId())+L".log");
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    HANDLE output=CreateFileW(log.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(output==INVALID_HANDLE_VALUE)return nullptr;
    HANDLE input=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(input==INVALID_HANDLE_VALUE){CloseHandle(output);return nullptr;}
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
    if(!size){CloseHandle(input);CloseHandle(output);return nullptr;}
    std::vector<unsigned char> storage(size);
    auto attrs=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if(!InitializeProcThreadAttributeList(attrs,1,0,&size)){CloseHandle(input);CloseHandle(output);return nullptr;}
    HANDLE handles[]={input,output};
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=input;si.StartupInfo.hStdOutput=output;si.StartupInfo.hStdError=output;si.lpAttributeList=attrs;
    PROCESS_INFORMATION pi{};
    auto command=L"\""+exe.wstring()+L"\" "+args;
    const bool ready=UpdateProcThreadAttribute(attrs,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof(handles),nullptr,nullptr)!=FALSE;
    const bool is_server=std::wstring(binary)==L"csce_server.exe";
    const wchar_t* marker=is_server?L"CST_NATIVE_MANAGED_SERVER":L"CST_NATIVE_TRANSITION";
    const bool configured=SetEnvironmentVariableW(marker,L"1")!=FALSE;
    const bool started=ready&&configured&&CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,
        CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,root.c_str(),&si.StartupInfo,&pi)!=FALSE;
    if(configured)SetEnvironmentVariableW(marker,nullptr);
    DeleteProcThreadAttributeList(attrs);CloseHandle(input);CloseHandle(output);
    if(!started)return nullptr;
    CloseHandle(pi.hThread);return pi.hProcess;
}
// Native UI command-line mode; no setup HWND or message loop.
int native_handoff(int argc,wchar_t** argv){
    const bool launch=std::wstring(argv[1])==L"--native-launch";
    if(argc!=(launch?8:7))return 2;
    const int i=launch?3:2;
    auto mode_text=ascii(argv[i]),ip=ascii(argv[i+1]),name=ascii(argv[i+2]),id=ascii(argv[i+3]);
    if(mode_text!="0"&&mode_text!="1"&&mode_text!="2")return 2;
    const auto m=static_cast<Mode>(mode_text[0]-'0');
    unsigned count=0;if(!csce_catalog::slot_count(ascii(argv[i+4]),count))return 2;
    if(!fs::is_regular_file(root/L"fsgame.ltx")||!fs::is_regular_file(root/L"bin"/L"xrEngine.exe")||
       !fs::is_regular_file(root/L"bin"/L"csce_launcher.exe")||!fs::is_regular_file(root/L"bin"/L"csce_bridge.dll")||
       (m!=Mode::Join&&!fs::is_regular_file(root/L"bin"/L"csce_server.exe")))return 10;
    if(m==Mode::Resume){
        scan();const auto it=campaigns.find(id);
        if(it==campaigns.end())return 4;
        name=it->second.owner;count=it->second.slots;
    }
    csce_coop_menu::Plan p;if(!csce_coop_menu::plan(m,ip,name,id,count,p))return 2;
    if(m==Mode::Create&&fs::exists(root/L"cst_campaigns"/(L"campaign_"+wide(id))))return 3;
    if(m==Mode::Join){
        using csce_browser::JoinState;
        switch(csce_browser::query(ip).state()){
        case JoinState::Ready:break;
        case JoinState::InvalidAddress:return 2;
        case JoinState::NoConnection:return 5;
        case JoinState::NoProtocol:return 6;
        case JoinState::Incompatible:return 7;
        case JoinState::Full:return 8;
        case JoinState::DiskFault:return 9;
        }
    }
    if(!launch)return 0;
    const std::wstring pid=argv[2];
    if(pid.empty()||pid.size()>10||pid.find_first_not_of(L"0123456789")!=std::wstring::npos)return 2;
    const auto n=std::stoull(pid);if(!n||n>0xffffffffULL)return 2;
    HANDLE old=OpenProcess(SYNCHRONIZE,FALSE,static_cast<DWORD>(n));
    if(old){const auto w=WaitForSingleObject(old,30000);CloseHandle(old);if(w!=WAIT_OBJECT_0)return 1;}
    else if(GetLastError()!=ERROR_INVALID_PARAMETER)return 1;
    if(!p.server.empty()){
        HANDLE h=cst_native_spawn_service(L"csce_server.exe",wide(p.server));if(!h)return 1;
        bool ready=false;
        for(int attempt=0;attempt<10&&running(h);++attempt){
            const auto v=csce_browser::query(ip);
            if(v.reachable&&v.info.available()&&v.info.campaign==id&&v.info.host==name){ready=true;break;}
            Sleep(150);
        }
        CloseHandle(h);if(!ready)return 5;
    }
    HANDLE game=cst_native_spawn_service(L"csce_launcher.exe",wide(p.worker));
    if(!game)return 1;CloseHandle(game);return 0;
}
