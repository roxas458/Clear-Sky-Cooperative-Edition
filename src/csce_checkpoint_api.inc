int cst_checkpoint_request(int publish,const char* path) {
    try {
        if (!path || !*path || publish<0 || publish>2) return 0;
        std::lock_guard<std::mutex> lock(data);
        if (stop || hide_pending || !current_self || !current_host || checkpoint.pending ||
            (publish && current_self!=current_host)) return 0;
        checkpoint.reset();
        checkpoint.path=std::filesystem::path(path);
        checkpoint.upload=publish!=0;checkpoint.first=publish==2;
        checkpoint.result="QUEUED";
        checkpoint.pending=true;
        return 1;
    } catch (...) { return 0; }
}
int cst_checkpoint_status(char* output,unsigned capacity) {
    std::lock_guard<std::mutex> lock(data);
    return copy_world(checkpoint.result,output,capacity);
}
