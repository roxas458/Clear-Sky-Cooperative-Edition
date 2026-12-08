#include "../src/csce_engine_opt.hpp"
#include <iostream>
#include <random>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace csce_engine_opt;
int main(){
    Scratch s;auto& a=s.get(4096);auto* p=a.data();
    a[0]='X';a[1]='Y';CHECK(s.get(4096).data()==p&&a[0]==0&&a[1]=='Y');
    s.release();CHECK(s.bytes.empty()&&s.bytes.capacity()==0);
    Timings t;t.record(10);t.record(30);CHECK(t.calls==2&&t.mean()==20&&t.peak_us==30&&t.last_us==30);
    {Measure m(t);}CHECK(t.calls==3);
    auto less=[](int a,int b){return a<b;};
    std::mt19937 rng(24);
    for(unsigned cap:{0u,1u,7u,1024u}){
        for(unsigned n:{0u,1u,6u,7u,8u,2048u,12000u}){
            std::vector<int> full,rows;
            BoundedBest<int,decltype(less)> best(rows,cap,less);
            for(unsigned i=0;i<n;++i){int v=int(rng()%30000);full.push_back(v);best.add(v);CHECK(rows.size()<=cap);}
            CHECK(best.finish()==(n>cap));
            if(n>cap){std::sort(full.begin(),full.end());full.resize(cap);}
            CHECK(rows==full);
        }
    }
    DynamicAge age;std::string out;
    CHECK(age.set("DYN 9 2 1200 1 body",2,1200));
    CHECK(age.fresh("DYN 9 2 1200 1 body",500,out)&&out=="DYN 9 2 1700 1 body");
    CHECK(!age.fresh("DYN 9 2 1200 1 body",1501,out));
    CHECK(age.set("DYN 9 2 3900 1 body",2,3900));
    CHECK(age.fresh("DYN 9 2 3900 1 body",100,out)&&out=="DYN 9 2 4000 1 body");
    CHECK(!age.fresh("DYN 9 2 3900 1 body",101,out));
    CHECK(age.set("DYN 9 0 0 0 body",0,0)&&age.fresh("DYN 9 0 0 0 body",900,out)&&out=="DYN 9 0 0 0 body");
    CHECK(!age.set("DYN 9 2 5",2,5)&&!age.valid);
    CHECK(!age.set("DYN 9 2 5 1 body",2,6));
    // A caller-owned output buffer keeps capacity across large age updates.
    const std::string wire="DYN 9 2 1200 1 "+std::string(100000,'x');
    CHECK(age.set(wire,2,1200));
    CHECK(age.fresh(wire,0,out)&&out==wire);
    const auto reserved=out.capacity();
    CHECK(age.fresh(wire,200,out)&&out.capacity()==reserved);
    CHECK(out.rfind("DYN 9 2 1400 1 ",0)==0&&out.size()==wire.size());
    CHECK(!age.fresh(wire,1501,out));
    std::cout<<"PASS reusable scratch, bounded selection equivalence, age adjustment and timing\n";
}
