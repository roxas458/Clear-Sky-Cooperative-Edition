int cst_teamplay_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;teamplay_enabled=true;
        if(teamplay_snapshot.empty()||Clock::now()-teamplay_received>seconds(3))return 0;
        return copy_world(teamplay_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_teamplay_signal(unsigned long long epoch,int signal){
    try{
        if(signal<0||signal>4)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!teamplay_enabled||teamplay_busy||!teamplay_pending.empty())return 0;
        teamplay_pending="TEAMSIGNAL "+std::to_string(signal);teamplay_result.clear();
        return 1;
    }catch(...){return 0;}
}
int cst_teamplay_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;std::lock_guard<std::mutex> l(data);
        if(teamplay_result.empty())return 0;
        const int n=copy_world(teamplay_result,output,capacity);
        if(n>0)teamplay_result.clear();
        return n;
    }catch(...){return -1;}
}
