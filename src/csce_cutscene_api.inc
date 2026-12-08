int cst_cutscene_submit(const char* fields){
    if(!fields)return 0;
    const std::string text(fields);
    if(text.size()>csce_cutscene::wire_limit)return 0;
    std::istringstream in(text);csce_cutscene::Sample sample;
    if(!csce_cutscene::parse_sample(in,sample))return 0;
    std::lock_guard<std::mutex> l(data);
    if(stop)return 0;
    cst_scene.local=sample;cst_scene.sampled=Clock::now();cst_scene.enabled=true;
    return 1;
}
int cst_cutscene_read(char* output,unsigned capacity){
    std::lock_guard<std::mutex> l(data);
    if(!cst_scene.enabled||cst_scene.self!=current_self||cst_scene.host!=current_host||
       Clock::now()-cst_scene.received>=csce_cutscene::lifetime)return copy_world("CUT1 0 0 0 0",output,capacity);
    auto view=cst_scene.remote;
    if(Clock::now()-cst_scene.received>=csce_cutscene::playback_lease)view.scene.pose={};
    return copy_world(csce_cutscene::encode(view),output,capacity);
}
