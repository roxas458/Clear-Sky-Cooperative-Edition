// UI actions use the existing joined socket and party generation.
int cst_lobby_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        lobby_enabled=true;
        if(lobby_snapshot.empty()||Clock::now()-lobby_received>seconds(3))return 0;
        return copy_world(lobby_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_lobby_action(unsigned long long epoch,int action){
    try{
        if(action<0||action>3)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!story_enabled||!lobby_enabled||lobby_busy||
           !lobby_pending.empty()||!lobby_result.empty()||lobby_snapshot.empty()||
           Clock::now()-lobby_received>seconds(3))return 0;
        cst_lobby::View v;
        if(!cst_lobby::decode(lobby_snapshot,v)||v.self!=current_self||v.host!=current_host)return 0;
        if(action>=2&&current_self!=current_host)return 0;
        if(action==2&&!v.can_start())return 0;
        const auto revision=std::to_string(v.revision);
        lobby_pending=action==2?"LOBBYSTART "+revision:action==3?"LOBBYREOPEN "+revision:
            "LOBBYREADY "+revision+(action?" 1":" 0");
        return 1;
    }catch(...){return 0;}
}
int cst_lobby_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(lobby_result.empty())return 0;
        const int n=copy_world(lobby_result,output,capacity);
        if(n>0)lobby_result.clear();return n;
    }catch(...){return -1;}
}
