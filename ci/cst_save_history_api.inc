int cst_checkpoint_history(){
    try{
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending||checkpoint.pending)return 0;
        checkpoint.reset();checkpoint.history_only=true;
        checkpoint.result="QUEUED";checkpoint.pending=true;return 1;
    }catch(...){return 0;}
}
int cst_checkpoint_fetch_revision(unsigned long long revision,const char* path){
    try{
        if(!revision||!path||!*path)return 0;
        std::filesystem::path target(path);
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending||checkpoint.pending)return 0;
        checkpoint.reset();checkpoint.selected_revision=revision;
        checkpoint.path=std::move(target);checkpoint.result="QUEUED";checkpoint.pending=true;
        return 1;
    }catch(...){return 0;}
}
