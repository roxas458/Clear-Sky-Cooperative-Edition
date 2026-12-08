#include "../src/csce_save_history.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
namespace fs=std::filesystem;
using csce_save_history::Checkpoint;
std::string cmd(Checkpoint& s,unsigned id,const std::string& command){
    std::istringstream in(command);return s.process(id,1,in);
}
std::string sample(char c){
    std::string b(5000,c);
    for(unsigned i=0;i<4;++i)b[i]=char(255);
    b[4]=7;b[5]=b[6]=b[7]=0;b[8]=16;b[9]=b[10]=b[11]=0;return b;
}
bool publish(Checkpoint& s,const std::string& b){
    if(cmd(s,1,"START "+std::to_string(b.size()))!="OK START")return false;
    for(size_t n=0;n<b.size();n+=csce_checkpoint::chunk)
        if(cmd(s,1,"PUT "+std::to_string(n)+" "+csce_checkpoint::encode(b,n))!="OK PUT")return false;
    return cmd(s,1,"COMMIT")=="OK COMMIT";
}
int main(){
    const auto path=fs::temp_directory_path()/("cst_history_"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(path))return 1;
    struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{path};
    {
        csce_persist::Disk d;d.open(path);Checkpoint save;save.attach(d);
        CHECK(cmd(save,2,"HISTORY")=="HISTORY 0");
        for(char c='A';c<='E';++c)CHECK(publish(save,sample(c)));
        CHECK(save.revision==5);
        CHECK(cmd(save,2,"HISTORY")=="HISTORY 4 5:5000 4:5000 3:5000 2:5000");
        CHECK(cmd(save,2,"META2 0")=="SAVE2 5 5000 "+std::to_string(csce_checkpoint::checksum(sample('E'))));
        CHECK(cmd(save,2,"META2 2")=="SAVE2 2 5000 "+std::to_string(csce_checkpoint::checksum(sample('B'))));
        CHECK(cmd(save,2,"GET 2 4096")=="DATA "+csce_checkpoint::encode(sample('B'),4096));
        CHECK(cmd(save,2,"GET 1 0")=="ERR checkpoint_changed");
        CHECK(cmd(save,2,"META2 1")=="ERR no_checkpoint");
        CHECK(cmd(save,2,"START 5000")=="ERR host_only");
        CHECK(cmd(save,1,"START 5000")=="OK START");
        CHECK(cmd(save,1,"PUT 0 "+csce_checkpoint::encode(sample('F'),0))=="OK PUT");
        CHECK(cmd(save,1,"COMMIT")=="ERR checkpoint");
    }
    {
        csce_persist::Disk d;d.open(path);Checkpoint save;save.attach(d);
        CHECK(cmd(save,2,"HISTORY")=="HISTORY 4 5:5000 4:5000 3:5000 2:5000");
        fs::create_directory(path/"checkpoint.cst.tmp");
        CHECK(!publish(save,sample('F'))&&d.fault);
        CHECK(save.revision==5&&save.published==sample('E'));
        CHECK(cmd(save,2,"GET 5 0")=="DATA "+csce_checkpoint::encode(sample('E'),0));
        CHECK(cmd(save,2,"GET 2 0")=="ERR checkpoint_changed");
    }
    {
        csce_persist::Disk d;d.open(path);Checkpoint save;save.attach(d);
        CHECK(cmd(save,2,"HISTORY")=="HISTORY 3 5:5000 4:5000 3:5000");
        CHECK(save.published==sample('E'));
        fs::remove(path/"checkpoint.cst.tmp");
        CHECK(publish(save,sample('F')));
        CHECK(cmd(save,2,"HISTORY")=="HISTORY 4 6:5000 5:5000 4:5000 3:5000");
        std::ofstream corrupt(path/"checkpoint_history_0.cst",std::ios::binary|std::ios::trunc);
        corrupt<<"bad";corrupt.close();
        bool rejected=false;try{Checkpoint bad;bad.attach(d);}catch(...){rejected=true;}
        CHECK(rejected);
    }
    Checkpoint ephemeral;
    CHECK(publish(ephemeral,sample('A'))&&publish(ephemeral,sample('B')));
    CHECK(cmd(ephemeral,2,"HISTORY")=="HISTORY 1 2:5000");
    CHECK(cmd(ephemeral,2,"GET 1 0")=="ERR checkpoint_changed");
    std::cout<<"PASS bounded history, restart, revision reads, interrupted commit and corrupt archive rejection\n";
}
