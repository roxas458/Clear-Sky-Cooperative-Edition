#include "../src/csce_native_stash.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
using namespace csce_stash;
std::string begin(Ledger& s,unsigned p,bool ready,bool deposit,const std::string& data){
    std::istringstream in(data);return s.begin(p,ready,deposit,in);
}
std::string finish(Ledger& s,unsigned p,bool ok,Id id){
    std::istringstream in(std::to_string(id));return s.finish(p,ok,in);
}
int main(){
    Ledger s;
    CHECK(s.items.empty()&&s.pending.empty()&&!s.touched);
    s.scope_changed();CHECK(!s.frozen);
    CHECK(begin(s,1,false,true,"bread")=="ERR stash_not_near_host");
    CHECK(begin(s,1,true,true,"quest_item")=="ERR invalid_stash_item");
    CHECK(begin(s,1,true,true,"bread extra")=="ERR invalid_stash_item");
    CHECK(begin(s,1,true,false,"-1")=="ERR invalid_stash_serial");
    CHECK(begin(s,1,true,false,"18446744073709551616")=="ERR invalid_stash_serial");
    CHECK(begin(s,1,true,true,"bread").rfind("NINVTX ",0)==0);
    const auto deposit=s.pending.at(1).id;
    CHECK(s.items.empty()&&s.pending.size()==1);
    CHECK(begin(s,1,true,true,"bread")=="ERR stash_pending");
    CHECK(finish(s,2,true,deposit)=="ERR stash_ticket");
    CHECK(finish(s,1,true,deposit)=="NINVOK "+std::to_string(deposit));
    CHECK(s.items.size()==1&&s.items.at(deposit).section=="bread");
    CHECK(finish(s,1,true,deposit)=="ERR stash_ticket");
    CHECK(begin(s,2,true,false,std::to_string(deposit)).rfind("NINVTX ",0)==0);
    const auto withdrawal=s.pending.at(2).id;
    CHECK(withdrawal!=deposit&&s.items.empty());
    CHECK(begin(s,1,true,false,std::to_string(deposit))=="ERR stash_missing");
    CHECK(finish(s,1,true,withdrawal)=="ERR stash_ticket");
    CHECK(finish(s,2,true,withdrawal)=="NINVOK "+std::to_string(withdrawal));
    CHECK(finish(s,2,true,withdrawal)=="ERR stash_ticket"&&s.items.empty());
    s.scope_changed();CHECK(s.frozen&&s.reason=="scope_changed");
    CHECK(begin(s,1,true,true,"medkit")=="ERR stash_frozen");

    Ledger fail;
    CHECK(begin(fail,1,true,true,"bandage").rfind("NINVTX ",0)==0);
    auto id=fail.pending.at(1).id;
    CHECK(finish(fail,1,true,id).rfind("NINVOK ",0)==0);
    CHECK(begin(fail,2,true,false,std::to_string(id)).rfind("NINVTX ",0)==0);
    auto grant=fail.pending.at(2).id;
    CHECK(finish(fail,2,false,grant)=="ERR stash_frozen");
    CHECK(fail.items.empty()&&fail.pending.empty()&&fail.uncertain.count(grant));
    CHECK(fail.view(2).find("FROZEN native_uncertain")!=std::string::npos);

    Ledger expired;
    CHECK(begin(expired,1,true,true,"medkit").rfind("NINVTX ",0)==0);
    const auto expired_id=expired.pending.at(1).id;
    expired.sweep(expired.pending.at(1).expires);
    CHECK(expired.frozen&&expired.items.empty()&&expired.uncertain.count(expired_id));
    CHECK(finish(expired,1,true,expired_id)=="ERR stash_frozen");

    Ledger disconnected;
    CHECK(begin(disconnected,1,true,true,"bread").rfind("NINVTX ",0)==0);
    disconnected.leave(1);
    CHECK(disconnected.frozen&&disconnected.uncertain.size()==1&&disconnected.items.empty());

    Ledger full;
    for(unsigned i=0;i<capacity-1;++i){
        CHECK(begin(full,1,true,true,"bread").rfind("NINVTX ",0)==0);
        CHECK(finish(full,1,true,full.pending.at(1).id).rfind("NINVOK ",0)==0);
    }
    CHECK(begin(full,1,true,true,"bread").rfind("NINVTX ",0)==0);
    CHECK(begin(full,2,true,true,"bread")=="ERR stash_full");
    CHECK(finish(full,1,true,full.pending.at(1).id).rfind("NINVOK ",0)==0);
    CHECK(full.items.size()==capacity);
    CHECK(begin(full,2,true,true,"bread")=="ERR stash_full");
    std::cout<<"PASS: native stash ticket lifecycle, unique serial ownership, proximity, duplicate ACKs, uncertain grants and capacity\n";
}
