// Native UI command-line mode; no setup HWND or message loop.
int native_handoff(int argc,wchar_t** argv){
    const bool launch=std::wstring(argv[1])==L"--native-launch";
    if(argc!=(launch?8:7))return 2;
    const int i=launch?3:2;
    auto mode_text=ascii(argv[i]),ip=ascii(argv[i+1]),name=ascii(argv[i+2]),id=ascii(argv[i+3]);
    if(mode_text!="0"&&mode_text!="1"&&mode_text!="2")return 2;
    const auto m=static_cast<Mode>(mode_text[0]-'0');
    unsigned count=0;if(!cst_catalog::slot_count(ascii(argv[i+4]),count))return 2;
    if(!fs::is_regular_file(root/L"fsgame.ltx")||!fs::is_regular_file(root/L"bin"/L"xrEngine.exe")||
       !fs::is_regular_file(root/L"bin"/L"cst_launcher.exe")||!fs::is_regular_file(root/L"bin"/L"cst_bridge.dll")||
       (m!=Mode::Join&&!fs::is_regular_file(root/L"bin"/L"cst_server.exe")))return 10;
    if(m==Mode::Resume){
        scan();const auto it=campaigns.find(id);
        if(it==campaigns.end())return 4;
        name=it->second.owner;count=it->second.slots;
    }
    cst_coop_menu::Plan p;if(!cst_coop_menu::plan(m,ip,name,id,count,p))return 2;
    if(m==Mode::Create&&fs::exists(root/L"cst_campaigns"/(L"campaign_"+wide(id))))return 3;
    if(m==Mode::Join){
        using cst_browser::JoinState;
        switch(cst_browser::query(ip).state()){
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
    // Keep a minimized host console available for explicit server shutdown.
    auto start_minimized=[&](const wchar_t* binary,const std::wstring& args)->HANDLE{
        const auto exe=root/L"bin"/binary;
        auto command=L"\""+exe.wstring()+L"\" "+args;
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWMINNOACTIVE;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,nullptr,root.c_str(),&si,&pi))return nullptr;
        CloseHandle(pi.hThread);return pi.hProcess;
    };
    if(!p.server.empty()){
        HANDLE h=start_minimized(L"cst_server.exe",wide(p.server));if(!h)return 1;
        bool ready=false;
        for(int attempt=0;attempt<10&&running(h);++attempt){
            const auto v=cst_browser::query(ip);
            if(v.reachable&&v.info.available()&&v.info.campaign==id&&v.info.host==name){ready=true;break;}
            Sleep(150);
        }
        CloseHandle(h);if(!ready)return 5;
    }
    HANDLE game=start_minimized(L"cst_launcher.exe",wide(p.worker));
    if(!game)return 1;CloseHandle(game);return 0;
}
