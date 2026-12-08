// The game thread submits an operation. The existing network worker owns its
// byte buffer and performs one bounded exchange per iteration.
struct CheckRequest {
    uint64_t generation=0;
    bool pending=false;
    bool upload=false,first=false,history_only=false;
    uint64_t selected_revision=0;
    std::filesystem::path path;
    std::string result="IDLE";
    void reset() {
        ++generation; pending=false; upload=false;first=false;history_only=false;selected_revision=0;path.clear(); result="IDLE";
    }
} checkpoint;

struct CheckTransfer {
    uint64_t generation=0, revision=0;
    size_t size=0, offset=0;
    bool upload=false, first=false, active=false,history_only=false,verified=false;
    uint64_t selected_revision=0,expected_checksum=0;
    std::string bytes;
    std::filesystem::path path;

    void finish(const std::string& message) {
        std::lock_guard<std::mutex> lock(data);
        if (generation==checkpoint.generation) {
            checkpoint.result=message;
            checkpoint.pending=false;
        }
        active=false; bytes.clear();
    }
    bool advance(Sock fd) {
        bool start=false;
        {
            std::lock_guard<std::mutex> lock(data);
            if (!checkpoint.pending) { active=false; bytes.clear(); return true; }
            start=!active || generation!=checkpoint.generation;
            if (start) {
                generation=checkpoint.generation; path=checkpoint.path; upload=checkpoint.upload;first=checkpoint.first;
                history_only=checkpoint.history_only;selected_revision=checkpoint.selected_revision;verified=false;expected_checksum=0;
                active=true; offset=size=0; bytes.clear();
            }
        }
        std::string command, reply;
        if(start&&history_only){
            if(!exchange(fd,"CHECKPOINT HISTORY",reply))return false;
            if(reply.rfind("HISTORY ",0)==0&&reply.size()<160)finish(reply);
            else finish("ERR history_unavailable");
            return true;
        }
        if (start && upload) {
            std::ifstream input(path,std::ios::binary|std::ios::ate);
            auto length=input.tellg();
            if (length<=12 || length>std::streamoff(csce_checkpoint::limit)) {finish("ERR size_or_file");return true;}
            bytes.resize(static_cast<size_t>(length));
            input.seekg(0);
            if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) || !csce_checkpoint::header_ok(bytes)) {
                finish("ERR invalid_save");return true;
            }
            size=bytes.size();
            command="START "+std::to_string(size);
        } else if (start) {
            command="META2 "+std::to_string(selected_revision);
        } else if (upload && offset==size) {
            command="COMMIT";
        } else if (upload) {
            command="PUT "+std::to_string(offset)+" "+csce_checkpoint::encode(bytes,offset);
        } else {
            command="GET "+std::to_string(revision)+" "+std::to_string(offset);
        }
        if (!exchange(fd,std::string(first?"FIRSTCHECKPOINT ":"CHECKPOINT ")+command,reply)) return false;
        if (upload) {
            const std::string expected=start?"OK START":offset==size?"OK COMMIT":"OK PUT";
            if (reply!=expected) {finish("ERR rejected");return true;}
            if (!start && offset==size) {finish("PUBLISHED");return true;}
            if (!start) offset+=std::min(csce_checkpoint::chunk,size-offset);
        } else if (start) {
            // Old servers understand only META. Never silently substitute
            // latest for a specifically requested historical revision.
            const bool legacy=!selected_revision&&reply=="ERR checkpoint";
            if(legacy){
                if(!exchange(fd,"CHECKPOINT META",reply))return false;
            }
            std::istringstream meta(reply); std::string tag,extra;
            if(!(meta>>tag>>revision>>size)||!revision||size<=12||size>csce_checkpoint::limit||
               (selected_revision&&revision!=selected_revision)){
                finish("ERR no_checkpoint");return true;
            }
            if(tag=="SAVE2"){
                if(!(meta>>expected_checksum)||meta>>extra){finish("ERR checkpoint_metadata");return true;}
                verified=true;
            }else if(tag!="SAVE"||!legacy||selected_revision||meta>>extra){
                finish("ERR checkpoint_metadata");return true;
            }
            bytes.reserve(size);
        } else {
            if (reply.rfind("DATA ",0)!=0 || reply.size()-5!=2*std::min(csce_checkpoint::chunk,size-offset) ||
                !csce_checkpoint::decode(reply.substr(5),bytes)) {finish("ERR changed");return true;}
            offset=bytes.size();
            if (offset==size) {
                if (!csce_checkpoint::header_ok(bytes)) {finish("ERR invalid_save");return true;}
                if(verified&&csce_checkpoint::checksum(bytes)!=expected_checksum){finish("ERR checksum_mismatch");return true;}
                // Use a private staging directory and publish without replacing an existing file.
                const auto stamp=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
                const auto name="cst_team_r"+std::to_string(revision)+"_"+stamp;
                const auto temporary=path/(name+".tmp");
                if (!std::filesystem::create_directory(temporary)) {finish("ERR name_collision");return true;}
                struct Cleanup {
                    std::filesystem::path dir;
                    ~Cleanup(){std::error_code ec;std::filesystem::remove(dir/"part",ec);std::filesystem::remove(dir,ec);}
                } cleanup{temporary};
                std::ofstream output(temporary/"part",std::ios::binary);
                output.write(bytes.data(),static_cast<std::streamsize>(size)); output.close();
                if (!output) {finish("ERR writing_save");return true;}
                {
                    std::lock_guard<std::mutex> lock(data);
                    if (generation!=checkpoint.generation) return true;
#ifdef _WIN32
                    if (!MoveFileW((temporary/"part").c_str(),(path/(name+".sav")).c_str()))
                        throw std::runtime_error("publish save");
#else
                    std::filesystem::create_hard_link(temporary/"part",path/(name+".sav"));
#endif
                }
                finish("RECEIVED "+name);return true;
            }
        }
        std::lock_guard<std::mutex> lock(data);
        if (generation==checkpoint.generation)
            checkpoint.result="TRANSFER "+std::to_string(offset)+"/"+std::to_string(size);
        return true;
    }
};
