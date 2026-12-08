#include "../src/csce_replication_lab.hpp"
#include <cassert>
int main(){
    using namespace csce_lab;
    Room room;room.configure(32);
    auto t=Clock::now();
    unsigned ids[32]{};
    for(unsigned i=0;i<32;++i){
        assert(room.request(ids[i],"LABJOIN P"+std::to_string(i),t).rfind("OK LABJOIN ",0)==0);
        assert(room.request(ids[i],"LABPOSE 1 marsh "+std::to_string(i)+" 0 0",t)=="OK LABPOSE 1");
    }
    unsigned extra=0;
    assert(room.request(extra,"LABJOIN Extra",t)=="ERR lab_full");
    auto s=room.request(ids[0],"LABREAD 2 10",t);
    assert(s.find(" | 2 P1 1 1 0 0 | 3 P2 1 2 0 0")!=std::string::npos);
    assert(s.find("P3 ")==std::string::npos);
    assert(room.request(ids[1],"LABPOSE 1 cordon 0 0 0",t)=="ERR lab_sequence");
    assert(room.request(ids[1],"LABPOSE 2 cordon 0 0 0",t)=="OK LABPOSE 2");
    assert(room.request(ids[0],"LABREAD 1 10",t).find(" | 3 P2 ")!=std::string::npos);
    assert(room.request(ids[0],"LABREAD 17 10",t)=="ERR lab_arguments");
    auto later=t+std::chrono::seconds(4);
    assert(room.request(ids[0],"LABREAD 2 10",later)=="ERR lab_pose_required");
    assert(room.request(ids[0],"LABPOSE 2 marsh 0 0 0",later)=="OK LABPOSE 2");
    assert(room.request(ids[0],"LABREAD 2 10",later).find(" marsh 0")!=std::string::npos);
    room.leave(ids[1]);assert(!ids[1]);
    assert(room.request(extra,"LABJOIN Extra",later)=="OK LABJOIN 33");
    for(unsigned i=0;i<40;++i)assert(room.request(extra,"LABINFO",later).rfind("LABINFO 1 ",0)==0);
    assert(room.request(extra,"LABINFO",later)=="ERR lab_rate");
    assert(room.request(extra,"LABINFO",later+std::chrono::seconds(1)).rfind("LABINFO 1 ",0)==0);
    assert(room.request(extra,"JOIN Host",later+std::chrono::seconds(1))=="ERR lab_command");
    Connection observer(room);
    for(unsigned i=0;i<8;++i)assert(observer.request("LABINFO",later).rfind("LABINFO 1 ",0)==0);
    assert(observer.request("LABINFO",later)=="ERR lab_rate");
    assert(observer.request("LABINFO",later+std::chrono::seconds(1)).rfind("LABINFO 1 ",0)==0);
}
