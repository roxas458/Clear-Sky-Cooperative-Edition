#include "../src/csce_persistent_world.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
namespace fs=std::filesystem;
using namespace csce_persist;
std::string cmd(Checkpoint& s,unsigned id,const std::string& command){
    std::istringstream in(command);return s.process(id,1,in);
}
std::string begin(Stash& s,unsigned id,bool put,const std::string& value){
    std::istringstream in(value);return s.begin(id,true,put,in);
}
std::string ack(Stash& s,unsigned id,uint64_t ticket){
    std::istringstream in(std::to_string(ticket));return s.finish(id,true,in);
}
std::string sample(){
    std::string bytes(128,'a');
    for(unsigned i=0;i<4;++i)bytes[i]=char(255);
    bytes[4]=7;bytes[5]=bytes[6]=bytes[7]=0;
    bytes[8]=16;bytes[9]=bytes[10]=bytes[11]=0;return bytes;
}
int main(){
    const auto path=fs::temp_directory_path()/("cst_persist_test_"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(path))return 1;
    struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{path};
    std::string out;
    CHECK(unpack(envelope("example"),out)&&out=="example");
    auto damaged=envelope("example");damaged.back()='x';CHECK(!unpack(damaged,out));
    CHECK(!unpack(envelope("example")+"x",out));
    uint64_t deposit=0,grant=0,rev=0;
    const auto bytes=sample();CHECK(csce_checkpoint::header_ok(bytes));
    {
        Disk d;d.open(path);
        CHECK(!d.load("checkpoint.cst",out));
        bool locked=false;
        try{Disk another;another.open(path);}catch(...){locked=true;}
        CHECK(locked);
        Checkpoint save;save.attach(d);Stash stash;stash.attach(d);
        CHECK(cmd(save,2,"START 128")=="ERR host_only");
        CHECK(cmd(save,1,"START 128")=="OK START");
        CHECK(cmd(save,1,"PUT 0 "+csce_checkpoint::encode(bytes,0))=="OK PUT");
        CHECK(cmd(save,1,"COMMIT")=="OK COMMIT");rev=save.revision;
        CHECK(save.published_checksum()==checksum(bytes));
        CHECK(d.load("checkpoint.cst",out)&&out=="SAVE1 "+std::to_string(rev)+"\n"+bytes);
        CHECK(cmd(save,1,"START 128")=="OK START");save.reset();
        CHECK(cmd(save,1,"META")=="SAVE "+std::to_string(rev)+" 128");
        CHECK(cmd(save,1,"COMMIT")=="ERR checkpoint");
        CHECK(begin(stash,1,true,"bread").rfind("NINVTX ",0)==0);
        deposit=stash.pending.at(1).id;
        CHECK(d.load("stash.cst",out));
        csce_stash::Ledger crash;
        CHECK(stash_parse(out,crash)&&crash.frozen&&crash.uncertain.count(deposit)&&crash.items.empty());
        CHECK(ack(stash,1,deposit).rfind("NINVOK ",0)==0);
        CHECK(begin(stash,1,true,"bandage").rfind("NINVTX ",0)==0);
        CHECK(ack(stash,1,stash.pending.at(1).id).rfind("NINVOK ",0)==0);
        CHECK(begin(stash,2,false,std::to_string(deposit)).rfind("NINVTX ",0)==0);
        grant=stash.pending.at(2).id;
        CHECK(!stash.items.count(deposit)&&stash.items.size()==1);
        // No acknowledgement: simulate abrupt process termination.
    }
    {
        Disk d;d.open(path);
        Checkpoint save;save.attach(d);Stash stash;stash.attach(d);
        CHECK(save.revision==rev&&save.published==bytes&&save.published_checksum()==checksum(bytes));
        CHECK(cmd(save,2,"GET "+std::to_string(rev)+" 0")=="DATA "+csce_checkpoint::encode(bytes,0));
        CHECK(stash.frozen&&stash.pending.empty()&&stash.uncertain.count(grant));
        CHECK(stash.items.size()==1&&!stash.items.count(deposit)&&stash.next>=grant);
        CHECK(begin(stash,1,true,"bread")=="ERR stash_frozen");
        CHECK(ack(stash,2,grant)=="ERR stash_frozen");
        // Force the atomic temp-file open to fail, while keeping the old
        // committed checkpoint. No successful reply or overwrite is allowed.
        fs::create_directory(path/"checkpoint.cst.tmp");
        CHECK(cmd(save,1,"START 128")=="OK START");
        CHECK(cmd(save,1,"PUT 0 "+csce_checkpoint::encode(bytes,0))=="OK PUT");
        CHECK(cmd(save,1,"COMMIT")=="ERR persistence_failed"&&d.fault&&save.revision==rev);
        CHECK(save.published_checksum()==checksum(bytes));
        CHECK(begin(stash,1,true,"bread")=="ERR persistence_failed");
    }
    {
        Disk d;d.open(path);Checkpoint save;save.attach(d);
        CHECK(save.revision==rev&&save.published==bytes);
        std::ofstream corrupt(path/"checkpoint.cst",std::ios::binary|std::ios::trunc);
        corrupt<<"CSTP1 4 0\nbad!";corrupt.close();
        bool rejected=false;
        try{Checkpoint bad;bad.attach(d);}catch(...){rejected=true;}
        CHECK(rejected);
    }
    // Old ephemeral behavior is unchanged.
    Checkpoint ephemeral;
    CHECK(cmd(ephemeral,1,"START 128")=="OK START");
    CHECK(cmd(ephemeral,1,"PUT 0 "+csce_checkpoint::encode(bytes,0))=="OK PUT");
    CHECK(cmd(ephemeral,1,"COMMIT")=="OK COMMIT");
    ephemeral.reset();CHECK(cmd(ephemeral,2,"META")=="ERR no_checkpoint");
    std::cout<<"PASS: atomic checkpoint commit, exclusive lock, crash quarantine, disk failure and corruption rejection\n";
}
