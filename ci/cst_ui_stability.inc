// Called under data mutex only. Revalidate session identity and freshness
// in the same critical section as queueing a UI action.
static bool cst_ui_session_locked(unsigned long long epoch,bool require_map){
    if(stop||!current_self||(require_map&&!current_host)||hide_pending||epoch!=party_generation||
       party_snapshot.empty()||Clock::now()-party_received>seconds(3))return false;
    cst_party::Snapshot roster;
    if(!cst_party::parse(party_snapshot,roster)||roster.self!=current_self||
       roster.host!=current_host)return false;
    if(!require_map)return true;
    for(const auto& m:roster.members)
        if(m.id==current_self)return m.map!="-";
    return false;
}
int cst_ui_roster(char* output,unsigned capacity,unsigned long long* epoch){
    try{
        if(!output||!capacity||!epoch)return -1;
        output[0]=0;*epoch=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;
        if(!cst_ui_session_locked(party_generation,false))return 0;
        const int n=copy_world(party_snapshot,output,capacity);
        if(n>0)*epoch=party_generation;
        return n;
    }catch(...){return -1;}
}
int cst_ui_fetch(unsigned long long epoch,const char* path){
    try{
        if(!path||!*path)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||checkpoint.pending)return 0;
        // Construct the potentially throwing path before mutating the queue.
        std::filesystem::path target(path);
        checkpoint.reset();checkpoint.path=std::move(target);
        checkpoint.upload=false;checkpoint.result="QUEUED";checkpoint.pending=true;
        return 1;
    }catch(...){return 0;}
}
int cst_ui_ready(unsigned long long epoch,int ready){
    try{
        if(ready!=0&&ready!=1)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!story_enabled||story_busy||
           !story_command.empty()||!story_result.empty()||story_snapshot.empty()||
           Clock::now()-story_received>seconds(4))return 0;
        cst_story::Snapshot story;
        if(!cst_story::parse(story_snapshot,story)||story.host!=current_host||
           !story.members.count(current_self))return 0;
        story_command="STORYFULLREADY "+std::to_string(story.revision)+(ready?" 1":" 0");
        return 1;
    }catch(...){return 0;}
}
