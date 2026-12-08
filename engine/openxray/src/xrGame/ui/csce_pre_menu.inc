#ifdef _WIN32
// Private duplex IPC. Menu does not block waiting for a network reply.
static HANDLE cst_room_process(const std::string& args,HANDLE& in,HANDLE& out){
    in=out=nullptr;
    HANDLE child_in=nullptr,child_out=nullptr,write=nullptr,read=nullptr;
    auto cleanup=[&](){if(child_in)CloseHandle(child_in);if(child_out)CloseHandle(child_out);if(write)CloseHandle(write);if(read)CloseHandle(read);};
    try{
        const auto root=cst_native_root();if(root.empty())return nullptr;
        const auto exe=root/L"bin"/L"csce_coop_menu.exe";
        if(!std::filesystem::is_regular_file(exe))return nullptr;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        if(!CreatePipe(&child_in,&write,&sa,4096)||!CreatePipe(&read,&child_out,&sa,8192)||
           !SetHandleInformation(write,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(read,HANDLE_FLAG_INHERIT,0)){cleanup();return nullptr;}
        auto cmd=L"\""+exe.wstring()+L"\" --native-room "+std::to_wstring(GetCurrentProcessId())+L" "+std::wstring(args.begin(),args.end());
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
        si.wShowWindow=SW_HIDE;si.hStdInput=child_in;si.hStdOutput=child_out;si.hStdError=child_out;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)){cleanup();return nullptr;}
        CloseHandle(pi.hThread);in=write;out=read;write=read=nullptr;cleanup();return pi.hProcess;
    }catch(...){cleanup();return nullptr;}
}
void CUIMMShniaga::CstRoomStop(){
    if(m_cst_room_in){CloseHandle(m_cst_room_in);m_cst_room_in=nullptr;}
    if(m_cst_room_out){CloseHandle(m_cst_room_out);m_cst_room_out=nullptr;}
    if(m_cst_room){CloseHandle(m_cst_room);m_cst_room=nullptr;}
    m_cst_room_view={};m_cst_room_pending=false;m_cst_room_phase=0;m_cst_room_buffer.clear();m_cst_room_seen=0;m_cst_room_sent=0;
}
void CUIMMShniaga::CstRoomBegin(const std::string& args){
    const auto setup=args;
    CstRoomStop();CstStopProbe();CstPage(CstPageId::PreLobby);
    m_cst_room_args=setup;
    HANDLE in=nullptr,out=nullptr;
    m_cst_room=cst_room_process(setup,in,out);m_cst_room_in=in;m_cst_room_out=out;
    m_cst_room_seen=GetTickCount64();
    m_cst_room_message=m_cst_room?"Opening lobby...":"Cannot start lobby helper";
    CstLabels();
}
void CUIMMShniaga::CstRoomSend(const char* op){
    if(!m_cst_room||!m_cst_room_in||m_cst_room_pending||!m_cst_room_view.self||
       GetTickCount64()-m_cst_room_seen>4000)return;
    const auto cmd=std::string(op)+" "+std::to_string(m_cst_room_view.revision)+"\n";
    DWORD n=0;
    if(!WriteFile(m_cst_room_in,cmd.data(),static_cast<DWORD>(cmd.size()),&n,nullptr)||n!=cmd.size()){
        CstRoomStop();m_cst_room_message="Disconnected";
    }else{m_cst_room_pending=true;m_cst_room_sent=GetTickCount64();m_cst_room_phase=std::string(op)=="E"?1:0;m_cst_room_message="Waiting for server";}
    CstLabels();
}
void CUIMMShniaga::CstRoomPoll(){
    if(!m_cst_room)return;
    if(m_page!=epi_cst||m_cst_page!=CstPageId::PreLobby){CstRoomStop();return;}
    DWORD available=0,n=0;char buf[4096];bool changed=false;
    if(m_cst_room_out&&PeekNamedPipe(m_cst_room_out,nullptr,0,nullptr,&available,nullptr)&&available){
        const auto size=(std::min)(available,static_cast<DWORD>(sizeof(buf)));
        if(ReadFile(m_cst_room_out,buf,size,&n,nullptr)&&n)m_cst_room_buffer.append(buf,n);
        if(m_cst_room_buffer.size()>8192){CstRoomStop();m_cst_room_message="Invalid lobby response";CstLabels();return;}
        std::size_t nl;
        while((nl=m_cst_room_buffer.find('\n'))!=std::string::npos){
            auto line=m_cst_room_buffer.substr(0,nl);m_cst_room_buffer.erase(0,nl+1);
            csce_pre::View view;
            if(csce_pre::decode(line,view)){
                if(m_cst_room_view.self&&(view.self!=m_cst_room_view.self||view.revision<m_cst_room_view.revision)){
                    CstRoomStop();m_cst_room_message="Session changed - Retry";CstLabels();return;
                }
                m_cst_room_view=std::move(view);m_cst_room_seen=GetTickCount64();
                if(!m_cst_room_pending)m_cst_room_message.clear();changed=true;
            }else if(line=="ACK"&&m_cst_room_pending&&m_cst_room_phase==0){
                m_cst_room_pending=false;m_cst_room_sent=0;m_cst_room_message.clear();changed=true;
            }else if(line=="ENTER_OK"&&m_cst_room_pending&&m_cst_room_phase==1&&m_cst_room_view.released&&
                     m_cst_room_view.member(m_cst_room_view.self)&&m_cst_room_view.member(m_cst_room_view.self)->entered){
                m_cst_room_message="Preparing cooperative profile...";CstLabels();
                DWORD sent=0;
                if(!m_cst_room_in||!WriteFile(m_cst_room_in,"GO\n",3,&sent,nullptr)||sent!=3){
                    CstRoomStop();m_cst_room_message="Launch confirmation failed";CstLabels();return;
                }
                m_cst_room_phase=2;m_cst_room_sent=GetTickCount64();
            }else if(line=="WAIT_FIRST"&&m_cst_room_pending&&m_cst_room_phase==2){
                m_cst_room_seen=m_cst_room_sent=GetTickCount64();
                m_cst_room_message="Waiting for host first save...";changed=true;
            }else if(line.rfind("TRANSFER ",0)==0&&m_cst_room_pending&&m_cst_room_phase==2){
                const auto slash=line.find('/',9);
                uint64_t received=0,total=0;
                if(slash==std::string::npos||!csce_pre::number(line.substr(9,slash-9),received)||
                   !csce_pre::number(line.substr(slash+1),total)||!total||total>16*1024*1024||received>total){
                    CstRoomStop();m_cst_room_message="Invalid checkpoint progress";CstLabels();return;
                }
                m_cst_room_seen=m_cst_room_sent=GetTickCount64();
                m_cst_room_message="Checkpoint: "+std::to_string(received*100/total)+"%";changed=true;
            }else if(line=="COMMIT_OK"&&m_cst_room_pending&&m_cst_room_phase==2&&m_cst_room_view.released&&
                     m_cst_room_view.member(m_cst_room_view.self)&&m_cst_room_view.member(m_cst_room_view.self)->entered){
                // Do not reconstruct the main menu or resume menu animation
                // after the staged worker has committed to this handoff.
                CstPrepareShutdown();Console->Execute("quit");return;
            }else if(line.rfind("ERR ",0)==0){
                m_cst_room_pending=false;m_cst_room_phase=0;m_cst_room_sent=0;m_cst_room_message=line.substr(0,64);changed=true;
            }else{CstRoomStop();m_cst_room_message="Invalid lobby response";CstLabels();return;}
        }
    }
    const auto now=GetTickCount64();
    if(WaitForSingleObject(m_cst_room,0)!=WAIT_TIMEOUT||now-m_cst_room_seen>20000||
       (m_cst_room_pending&&now-m_cst_room_sent>10000)){
        const auto reason=m_cst_room_message;
        CstRoomStop();m_cst_room_message=reason.rfind("ERR ",0)==0?reason:"Lobby disconnected - Retry";changed=true;
    }
    if(changed)CstLabels();
}
#endif
