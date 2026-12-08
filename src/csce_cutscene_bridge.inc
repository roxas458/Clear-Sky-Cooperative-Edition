// Independent mailbox: no changes to story journal or checkpoint transfers.
// All mailbox access is serialized by the existing bridge data mutex.
struct CstSceneMailbox {
    csce_cutscene::Sample local;
    csce_cutscene::View remote;
    Clock::time_point sampled{},received{},next{};
    unsigned self=0,host=0;
    bool enabled=false;
    std::uint64_t generation=0;
    void reset(){const auto next_generation=generation+1;*this={};generation=next_generation;}
} cst_scene;
bool cst_scene_exchange(Sock fd){
    csce_cutscene::Sample sample;
    unsigned self=0,host=0;
    bool fresh=false;
    std::uint64_t generation=0;
    {
        std::lock_guard<std::mutex> l(data);
        const auto now=Clock::now();
        if(!cst_scene.enabled||!current_self||!current_host)return true;
        if(cst_scene.self!=current_self||cst_scene.host!=current_host){
            cst_scene.remote={};cst_scene.received={};cst_scene.next={};
            cst_scene.self=current_self;cst_scene.host=current_host;
        }
        if(now<cst_scene.next)return true;
        cst_scene.next=now+std::chrono::milliseconds(750);
        self=current_self;host=current_host;sample=cst_scene.local;generation=cst_scene.generation;
        fresh=now-cst_scene.sampled<csce_cutscene::lifetime;
    }
    std::string reply;
    if(self==host&&fresh){
        if(!exchange(fd,"CUTSCENE "+csce_cutscene::fields(sample),reply))return false;
        // A legacy or rejecting server does not authorize camera playback.
        if(reply!="OK CUTSCENE")return true;
    }
    if(!exchange(fd,"CUTSCENEREAD",reply))return false;
    csce_cutscene::View view;
    std::lock_guard<std::mutex> l(data);
    if(generation==cst_scene.generation&&self==current_self&&host==current_host&&cst_scene.enabled){
        cst_scene.remote=csce_cutscene::decode(reply,view)&&(!view.host||view.host==host)?view:csce_cutscene::View{};
        cst_scene.received=Clock::now();
    }
    return true;
}
