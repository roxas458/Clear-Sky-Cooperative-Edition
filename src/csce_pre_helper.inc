// Hidden pre-game control client. The game owns the visible menu.
// Pipes are inherited only by this helper, not its server/game children.
static bool pre_output(const std::string& line){
    const auto text=line+"\n";DWORD n=0;
    HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);
    return h&&h!=INVALID_HANDLE_VALUE&&WriteFile(h,text.data(),static_cast<DWORD>(text.size()),&n,nullptr)&&n==text.size();
}
struct PreLink {
    csce_browser::Socket sock;
    bool connect_to(const std::string& ip){
        sock.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(sock.value==INVALID_SOCKET)return false;
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(27040);
        if(InetPtonA(AF_INET,ip.c_str(),&a.sin_addr)!=1)return false;
        u_long mode=1;if(ioctlsocket(sock.value,FIONBIO,&mode))return false;
        if(connect(sock.value,reinterpret_cast<sockaddr*>(&a),sizeof(a))==SOCKET_ERROR){
            if(WSAGetLastError()!=WSAEWOULDBLOCK||!csce_browser::ready(sock.value,true,1500))return false;
            int err=0,len=sizeof(err);
            if(getsockopt(sock.value,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&len)||err)return false;
        }
        return true;
    }
    bool exchange(const std::string& cmd,std::string& reply,std::size_t capacity=csce_pre::capacity){
        // Pace every control request, including ticket retries and the final
        // commit checks. A transfer-only delay can still exhaust 12 credits/s
        // during a burst immediately before the first or after the last chunk.
        Sleep(110);
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        auto remaining=[&](){auto n=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();return n>0?static_cast<int>(n):0;};
        const auto text=cmd+"\n";std::size_t sent=0;reply.clear();
        while(sent<text.size()){
            if(!remaining()||!csce_browser::ready(sock.value,true,remaining()))return false;
            const int n=send(sock.value,text.data()+sent,static_cast<int>(text.size()-sent),0);
            if(n<=0)return false;sent+=static_cast<std::size_t>(n);
        }
        while(remaining()&&csce_browser::ready(sock.value,false,remaining())){
            char buf[8192];const int n=recv(sock.value,buf,sizeof(buf),0);if(n<=0)return false;
            for(int i=0;i<n;++i){
                if(buf[i]=='\n'){if(i!=n-1)return false;if(!reply.empty()&&reply.back()=='\r')reply.pop_back();return true;}
                if(reply.size()>=capacity-1)return false;reply+=buf[i];
            }
        }
        return false;
    }
};
static int native_room(int argc,wchar_t** argv){
    if(argc!=8&&argc!=9)return 2;
    const auto pid=ascii(argv[2]),mode_text=ascii(argv[3]),ip=ascii(argv[4]);
    auto name=ascii(argv[5]);const auto id=ascii(argv[6]);unsigned count=0;uint64_t parent_id=0;
    if(!csce_pre::number(pid,parent_id)||!parent_id||parent_id>0xffffffffULL||
       (mode_text!="0"&&mode_text!="1"&&mode_text!="2")||!csce_catalog::slot_count(ascii(argv[7]),count))return 2;
    const auto m=static_cast<Mode>(mode_text[0]-'0');
    // Accept old join flags for compatibility, but they no longer select
    // synchronization features. The native session policy is automatic.
    if(argc==9&&(m!=Mode::Join||(std::wstring(argv[8])!=L"--native-entities"&&
       std::wstring(argv[8])!=L"--native-npc")))return 2;
    HANDLE old=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,static_cast<DWORD>(parent_id));if(!old)return 2;
    struct Close{HANDLE h;~Close(){if(h)CloseHandle(h);}} parent_guard{old};
    const auto trace_dir=root/L"cst_profiles"/L"service_logs";
    std::error_code trace_ec;fs::create_directories(trace_dir,trace_ec);
    auto trace=[&](const char* phase){
        // Do not log tickets, connection secrets or save contents.
        try{
            std::ofstream out(trace_dir/(L"cst_transition."+std::to_wstring(GetCurrentProcessId())+L".log"),std::ios::app);
            out<<GetTickCount64()<<" "<<phase<<std::endl;
        }catch(...){}
    };
    trace("room opened");
    if(m==Mode::Resume){
        scan();const auto it=campaigns.find(id);if(it==campaigns.end()){pre_output("ERR campaign_missing");return 4;}
        name=it->second.owner;count=it->second.slots;
    }
    if(!fs::is_regular_file(root/L"fsgame.ltx")||!fs::is_regular_file(root/L"bin"/L"xrEngine.exe")||
       !fs::is_regular_file(root/L"bin"/L"csce_launcher.exe")||!fs::is_regular_file(root/L"bin"/L"csce_bridge.dll")||
       (m!=Mode::Join&&!fs::is_regular_file(root/L"bin"/L"csce_server.exe"))){pre_output("ERR missing_game_files");return 10;}
    csce_coop_menu::Plan p;if(!csce_coop_menu::plan(m,ip,name,id,count,p)){pre_output("ERR invalid_setup");return 2;}
    p.worker+=csce_coop_menu::native_sync_options(m);
    auto info=csce_browser::query(ip);
    bool fresh_local_campaign=false;
    if(m!=Mode::Join){
        auto matches=[&](){return info.reachable&&info.info.compatible()&&info.info.disk=="ok"&&info.info.campaign==id&&info.info.host==name&&info.info.players==0;};
        if(!matches()){
            if(info.connected){pre_output("ERR another_server_running");return 5;}
            if(m==Mode::Create&&fs::exists(root/L"cst_campaigns"/(L"campaign_"+wide(id)))){pre_output("ERR campaign_exists");return 3;}
            HANDLE server=cst_native_spawn_service(L"csce_server.exe",wide(p.server));
            if(!server){pre_output("ERR server_start");return 5;}
            Close server_guard{server};
            for(int attempt=0;attempt<10&&running(server)&&WaitForSingleObject(old,0)==WAIT_TIMEOUT;++attempt){
                info=csce_browser::query(ip);if(matches())break;Sleep(150);
            }
            if(!matches()||!running(server)){pre_output("ERR server_start");return 5;}
            fresh_local_campaign=m==Mode::Create;
        }
    }
    const bool live_join=m==Mode::Join&&info.info.players!=0;
    if(!info.reachable||!info.info.compatible()||info.info.disk!="ok"||info.info.campaign=="-"||(!live_join&&info.info.players)){
        pre_output("ERR pre_requires_idle_named_campaign");return 5;
    }
    if(live_join&&(info.info.phase!="host_relay"||!info.info.checkpoint||info.info.players>=info.info.slots)){
        pre_output("ERR live_unavailable");return 5;
    }
    WSADATA wsa{};if(WSAStartup(MAKEWORD(2,2),&wsa))return 5;
    struct Cleanup{~Cleanup(){WSACleanup();}} cleanup;
    PreLink link;std::string reply;
    if(!link.connect_to(ip)){pre_output("ERR pre_connect");return 5;}
    if(const char* raw=std::getenv("CST_ACCESS_TOKEN");raw&&*raw){
        const std::string token(raw);
        if(token.size()!=64||token.find_first_not_of("0123456789abcdef")!=std::string::npos||
           !link.exchange("AUTH "+name+" "+token,reply)||reply!="OK AUTH"){pre_output("ERR access_denied");return 5;}
    }
    csce_pre::View view;
    if(!link.exchange(std::string(live_join?"PRELIVE ":"PREJOIN ")+name,reply)){pre_output("ERR pre_connect");return 5;}
    if(!csce_pre::decode(reply,view)){pre_output(reply.rfind("ERR ",0)==0?reply:"ERR pre_protocol");return 5;}
    if(!pre_output(reply))return 1;
    const unsigned self=view.self;
    auto next=std::chrono::steady_clock::now()+std::chrono::seconds(1);
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);std::string pending;
    while(WaitForSingleObject(old,0)==WAIT_TIMEOUT){
        DWORD available=0,n=0;char buf[128];
        if(!PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr))return 0;
        if(available){
            if(available>sizeof(buf)||!ReadFile(input,buf,available,&n,nullptr)||!n)return 1;
            pending.append(buf,n);if(pending.size()>64)return 1;
            const auto nl=pending.find('\n');
            if(nl!=std::string::npos){
                if(nl+1!=pending.size())return 1;
                std::istringstream cmd(pending.substr(0,nl));pending.clear();
                std::string op,rev,extra;uint64_t revision=0;
                if(!(cmd>>op>>rev)||(cmd>>extra)||!csce_pre::number(rev,revision)||(op!="R"&&op!="U"&&op!="S"&&op!="E"))return 1;
                const auto request=op=="S"?"PRESTART "+rev:op=="E"?"PREENTER "+rev:"PREREADY "+rev+(op=="R"?" 1":" 0");
                if(!link.exchange(request,reply)){pre_output("ERR disconnected");return 5;}
                if(csce_pre::decode(reply,view)&&view.self==self){
                    if(!pre_output(reply))return 1;
                    if(op=="E"){
                        if(!view.released||!view.member(view.self)||!view.member(view.self)->entered)return 1;
                        bool go=false;
                        if(pre_output("ENTER_OK")){
                            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
                            std::string confirm;
                            while(std::chrono::steady_clock::now()<deadline&&WaitForSingleObject(old,0)==WAIT_TIMEOUT){
                                DWORD available=0,n=0;char buf[16];
                                if(!PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr))break;
                                if(available){
                                    if(available>sizeof(buf)||!ReadFile(input,buf,available,&n,nullptr)||!n)break;
                                    confirm.append(buf,n);
                                    if(confirm=="GO\n"){go=true;break;}
                                    if(confirm.size()>=3||std::string("GO\n").rfind(confirm,0)!=0)break;
                                }
                                Sleep(15);
                            }
                        }
                        if(!go){link.exchange("PREABORT",reply);return 1;}
                        // Prepare is not a committed handoff. Re-read after the UI
                        // authorizes it, then require a fresh server commit.
                        if(!link.exchange("PREREAD",reply)||!csce_pre::decode(reply,view)||view.self!=self||
                           !view.released||!view.member(self)||!view.member(self)->entered||
                           !link.exchange("PRECOMMIT "+std::to_string(view.revision),reply)||
                           !csce_pre::decode(reply,view)||view.self!=self||!view.released||
                           !view.member(self)||!view.member(self)->entered){
                            link.exchange("PREABORT",reply);pre_output("ERR handoff_changed_retry");return 5;
                        }
                        std::string ticket,committed_view=reply;
                        // Ticket issuance is idempotent for a committed member.
                        // A concurrent entrant may advance the shared revision.
                        // Retry only that read/issue operation, never readiness/start.
                        bool issued=false;
                        for(unsigned attempt=0;attempt<3;++attempt){
                            if(!link.exchange("PRETICKET "+std::to_string(view.revision),reply))break;
                            if(csce_pre::decode_ticket(reply,ticket)){issued=true;break;}
                            if(reply!="ERR pre_revision"||!link.exchange("PREREAD",reply)||
                               !csce_pre::decode(reply,view)||view.self!=self||!view.released||
                               !view.member(self)||!view.member(self)->entered)break;
                            committed_view=reply;
                        }
                        if(!issued){
                            link.exchange("PREABORT",reply);pre_output("ERR handoff_ticket");return 5;
                        }
                        // Ask the server for the checkpoint bound to this ticket.
                        // A changed checkpoint must not silently change the launch.
                        csce_boot::Plan boot;
                        if(!link.exchange("PREPLAN "+ticket,reply)||!csce_boot::decode(reply,boot)||
                           boot.campaign!=info.info.campaign||(boot.revision!=info.info.checkpoint&&!(m==Mode::Join&&!info.info.checkpoint))){
                            link.exchange("PREABORT",reply);pre_output("ERR campaign_plan_changed");return 5;
                        }
                        const bool waiting=m==Mode::Join&&!boot.revision&&!live_join;
                        if(waiting){
                            if(!link.exchange("PREWAIT "+ticket,reply)||reply!="OK WAIT"){
                                link.exchange("PREABORT",reply);pre_output("ERR first_start_wait");return 5;
                            }
                            const auto deadline=std::chrono::steady_clock::now()+std::chrono::minutes(9);
                            while(!boot.revision){
                                DWORD available=0;
                                if(std::chrono::steady_clock::now()>=deadline||
                                   WaitForSingleObject(old,0)!=WAIT_TIMEOUT||
                                   !PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr)||
                                   !pre_output("WAIT_FIRST")||!link.exchange("PREPLAN "+ticket,reply)||
                                   !csce_boot::decode(reply,boot)||boot.campaign!=info.info.campaign){
                                    link.exchange("PREABORT",reply);pre_output("ERR first_start_wait");return 5;
                                }
                                if(!boot.revision)Sleep(1000);
                            }
                        }
                        const auto boot_env=wide(csce_boot::encode(boot));
                        const bool start_new=csce_boot::request_new(boot,fresh_local_campaign,m==Mode::Create,
                            self==view.host&&name==info.info.host);
                        csce_boot::Temporary spool;
                        if(boot.revision){
                            std::string bytes;bytes.reserve(static_cast<std::size_t>(boot.size));
                            const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(40);
                            bool ok=true;
                            while(bytes.size()<boot.size){
                                DWORD available=0;
                                if(std::chrono::steady_clock::now()>=until||
                                   WaitForSingleObject(old,0)!=WAIT_TIMEOUT||
                                   !PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr)){ok=false;break;}
                                const auto cmd="PREGET "+ticket+" "+std::to_string(boot.revision)+" "+std::to_string(bytes.size());
                                if(!link.exchange(cmd,reply,2*csce_boot::transfer_chunk+64)||
                                   !csce_boot::append_chunk(boot,reply,bytes)){ok=false;break;}
                                if(!pre_output("TRANSFER "+std::to_string(bytes.size())+"/"+std::to_string(boot.size))){ok=false;break;}
                            }
                            if(!ok||!csce_checkpoint::header_ok(bytes)||!csce_boot::matches(boot,bytes)||
                               !spool.create(fs::temp_directory_path(),bytes)){
                                link.exchange("PREABORT",reply);pre_output("ERR checkpoint_transfer");return 5;
                            }
                        }
                        // Prepare the actual worker while the old game still owns its window.
                        // It must hold the target profile lock before we authorize the quit.
                        csce_transition::Gate stage;
                        if(!stage.create()){
                            link.exchange("PREABORT",reply);pre_output("ERR profile_preparation");return 5;
                        }
                        const auto secret=wide(ticket);
                        const bool staged=SetEnvironmentVariableW(L"CST_NATIVE_STAGE",stage.name.c_str())!=FALSE;
                        const bool transferred=staged&&SetEnvironmentVariableW(L"CST_HANDOFF_TICKET",secret.c_str())!=FALSE;
                        const bool spooled=SetEnvironmentVariableW(L"CST_BOOT_SPOOL",spool.path.empty()?nullptr:spool.path.c_str())!=FALSE||spool.path.empty();
                        const bool planned=transferred&&spooled&&SetEnvironmentVariableW(L"CST_BOOT_PLAN",boot_env.c_str())!=FALSE;
                        SetLastError(ERROR_SUCCESS);
                        const bool start_marked=SetEnvironmentVariableW(L"CST_BOOT_NEW",start_new?L"1":nullptr)!=FALSE||
                            (!start_new&&GetLastError()==ERROR_ENVVAR_NOT_FOUND);
                        HANDLE game=planned&&start_marked?cst_native_spawn_service(L"csce_launcher.exe",wide(p.worker)):nullptr;
                        SetEnvironmentVariableW(L"CST_BOOT_NEW",nullptr);
                        SetEnvironmentVariableW(L"CST_BOOT_PLAN",nullptr);
                        SetEnvironmentVariableW(L"CST_BOOT_SPOOL",nullptr);
                        SetEnvironmentVariableW(L"CST_HANDOFF_TICKET",nullptr);
                        SetEnvironmentVariableW(L"CST_NATIVE_STAGE",nullptr);
                        Close game_guard{game};
                        if(!game||!stage.prepared(game,old)||!running(game)){
                            link.exchange("PREABORT",reply);pre_output("ERR profile_preparation");return 5;
                        }
                        if(!link.exchange("PREPLAN "+ticket,reply)||reply!=csce_boot::encode(boot)){
                            link.exchange("PREABORT",reply);pre_output("ERR campaign_plan_changed");return 5;
                        }
                        if((waiting||live_join)&&(!link.exchange("PRESEAL "+ticket,reply)||reply!="OK SEAL")){
                            link.exchange("PREABORT",reply);pre_output("ERR first_start_wait");return 5;
                        }
                        trace("worker prepared; final plan checked");
                        if(!pre_output(committed_view)||!pre_output("COMMIT_OK")){trace("UI commit pipe failed");link.exchange("PREABORT",reply);return 1;}
                        trace("commit sent; awaiting original engine exit");
                        const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(csce_transition::parent_shutdown_ms);
                        bool closed=false;
                        while(std::chrono::steady_clock::now()<deadline){
                            const auto w=WaitForSingleObject(old,1000);
                            if(w==WAIT_OBJECT_0){
                                closed=true;
                                DWORD exit_code=0;
                                if(GetExitCodeProcess(old,&exit_code)){
                                    const auto message=std::string(exit_code?"original engine abnormal exit code ":"original engine clean exit code ")+std::to_string(exit_code);
                                    trace(message.c_str());
                                }else trace("original engine exit code unavailable");
                                break;
                            }
                            if(w!=WAIT_TIMEOUT){trace("parent process wait failed");break;}
                            if(waiting||live_join){if(!link.exchange("PREPLAN "+ticket,reply)||reply!=csce_boot::encode(boot)){trace("server plan changed during shutdown");break;}}
                            else if(!link.exchange("PREREAD",reply)||!csce_pre::decode(reply,view)||
                               view.self!=self||!view.released||!view.member(self)||!view.member(self)->entered){trace("room validation failed during shutdown");break;}
                        }
                        if(!closed||(!waiting&&!live_join&&(!link.exchange("PREREAD",reply)||!csce_pre::decode(reply,view)||
                           view.self!=self||!view.released||!view.member(self)||!view.member(self)->entered))){
                            trace(closed?"final room validation rejected":"original engine exit not confirmed");
                            stage.abort();link.exchange("PREABORT",reply);
                            if(closed)MessageBoxW(nullptr,L"Cooperative handoff expired. Reopen the game and retry.",L"CST",MB_OK|MB_ICONERROR);
                            return 1;
                        }
                        // Parent has exited and the server still confirms our committed seat.
                        if(!link.exchange("PREPLAN "+ticket,reply)||reply!=csce_boot::encode(boot)){
                            trace("final server checkpoint validation failed");stage.abort();
                            link.exchange("PREABORT",reply);MessageBoxW(nullptr,L"Campaign checkpoint changed. Reopen the game and retry.",L"CST",MB_OK|MB_ICONERROR);return 1;
                        }
                        // Release only the worker already holding the correct profile.
                        if(!running(game)||!stage.release()){
                            trace("worker exited or release event failed");stage.abort();
                            link.exchange("PREABORT",reply);
                            MessageBoxW(nullptr,L"Cooperative launch failed. Check service logs.",L"CST",MB_OK|MB_ICONERROR);return 1;
                        }
                        trace("worker released; original engine exited and server validated");
                        closesocket(link.sock.value);link.sock.value=INVALID_SOCKET;
                        return 0;
                    }
                    if(!pre_output("ACK"))return 1;
                }else if(!pre_output(reply.rfind("ERR ",0)==0?reply:"ERR pre_protocol"))return 1;
                next=std::chrono::steady_clock::now()+std::chrono::seconds(1);
            }
        }
        if(std::chrono::steady_clock::now()>=next){
            if(!link.exchange("PREREAD",reply)||!csce_pre::decode(reply,view)||view.self!=self){pre_output("ERR disconnected");return 5;}
            if(!pre_output(reply))return 1;
            next=std::chrono::steady_clock::now()+std::chrono::seconds(1);
        }
        Sleep(25);
    }
    return 0;
}
