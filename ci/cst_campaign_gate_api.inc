// UI mutations are queued under the existing bridge data mutex.
int cst_campaign_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        campaign_enabled=true;
        if(campaign_snapshot.empty()||Clock::now()-campaign_received>seconds(3))return 0;
        return copy_world(campaign_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_campaign_mode(unsigned long long epoch,int desired){
    try{
        if(desired!=0&&desired!=1)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||current_self!=current_host||
           !story_enabled||!campaign_enabled||campaign_busy||!campaign_pending.empty()||
           campaign_snapshot.empty()||Clock::now()-campaign_received>seconds(3))return 0;
        cst_campaign_gate::Report r;
        if(!cst_campaign_gate::parse(campaign_snapshot,r)||r.host!=current_host)return 0;
        campaign_pending=std::string("CAMPAIGNMODE ")+(r.guard?"1 ":"0 ")+(desired?"1":"0");
        campaign_result.clear();return 1;
    }catch(...){return 0;}
}
int cst_campaign_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(campaign_result.empty())return 0;
        const int n=copy_world(campaign_result,output,capacity);
        if(n>0)campaign_result.clear();
        return n;
    }catch(...){return -1;}
}
