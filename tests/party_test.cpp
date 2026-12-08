#include "../src/csce_party.hpp"
#include <iostream>
#define CHECK(x) do { if(!(x)) {std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;} } while(0)
int main(){
    using namespace csce_party;
    Snapshot s;
    CHECK(parse("PARTY 2 1 3 1 Host marsh csky 1 2 3 1 85 60 2 Guest cordon stalker 4 5 6 1 -1 -1 3 Loading - - 0 0 0 1 -1 -1",s));
    CHECK(s.self==2&&s.host==1&&s.members.size()==3);
    CHECK(s.members[0].health==85&&s.members[1].health==-1);
    CHECK(s.members[2].map=="-");
    Snapshot roundtrip;
    CHECK(parse(write(s),roundtrip)&&roundtrip.members[0].faction=="csky");
    CHECK(display(s.members[0],s.host)=="Host [HOST]");
    CHECK(percent(.845f)==85&&percent(0.f)==0&&percent(1.f)==100&&percent(2.f)==-1);
    const auto good=write(s);
    CHECK(!parse("PARTY 2 1 1 1 Host marsh csky 1 2 3 1 85 60",s));
    CHECK(!parse("PARTY 1 2 1 1 Host marsh csky 1 2 3 1 85 60",s));
    CHECK(!parse("PARTY 1 1 1 1 Host marsh csky 1 2 3 1 101 60",s));
    CHECK(!parse("PARTY 1 1 1 1 Host marsh csky 1 2 3 1 -1 60",s));
    CHECK(!parse("PARTY 1 1 1 1 Host - csky 1 2 3 1 -1 -1",s));
    CHECK(!parse("PARTY 1 1 1 1 Host marsh csky nan 2 3 1 85 60",s));
    CHECK(!parse("PARTY 1 1 2 1 Host marsh csky 1 2 3 1 85 60 1 Guest marsh csky 1 2 3 1 85 60",s));
    CHECK(!parse("PARTY 1 1 2 1 Host marsh csky 1 2 3 1 85 60 2 Host marsh csky 1 2 3 1 85 60",s));
    CHECK(!parse(good+" extra",s));
    CHECK(write(s)==good);
    CHECK(parse("PARTY 1 0 1 1 Guest - - 0 0 0 1 -1 -1",s));
    std::cout<<"PASS: bounded roster, unknown stats, host/self identity, loading state and validation\n";
}
