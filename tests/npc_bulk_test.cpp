#include "csce_npc_bulk.hpp"
#include <iostream>
using namespace std::chrono;
using T=steady_clock::time_point;
using csce_netopt::choose_npc_bulk;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<'\n';return 1;}}while(0)
T at(int ms){return T{}+milliseconds(ms);}
int main(){
    CHECK(choose_npc_bulk(at(0),{at(1),at(2),at(3)})==-1);
    CHECK(choose_npc_bulk(at(50),{at(51),at(1),at(2)})==1);
    CHECK(choose_npc_bulk(at(50),{at(50),at(1),at(2)})==0);
    CHECK(choose_npc_bulk(at(100),{at(100),at(1),at(2)})==0);
    CHECK(choose_npc_bulk(at(101),{at(101),at(1),at(2)})==1);
    CHECK(choose_npc_bulk(at(150),{at(150),at(90),at(0)})==2);
    CHECK(choose_npc_bulk(at(1000),{at(0),at(1),at(2)})==0);
    CHECK(choose_npc_bulk(at(10),{at(20),at(10),at(10)})==1);
    // Synthetic 50 ms service slots; no extra jobs and no earlier sends.
    std::array<T,3> due{at(1000),at(950),at(975)};
    std::array<unsigned,3> served{};
    for(int time=1000;time<=1100;time+=50){
        const int chosen=choose_npc_bulk(at(time),due);
        CHECK(chosen>=0&&due[chosen]<=at(time));
        if(time==1000)CHECK(chosen==0);
        ++served[chosen];due[chosen]=at(2000);
    }
    CHECK(served[0]==1&&served[1]==1&&served[2]==1);
    // Even when WORLD is due every slot, aged competitors get service.
    due={at(0),at(0),at(0)};served={};
    for(int time=0;time<=150;time+=50){
        const int chosen=choose_npc_bulk(at(time),due);
        CHECK(chosen>=0&&due[chosen]<=at(time));
        ++served[chosen];due[chosen]=at(time+(chosen==0?50:1000));
    }
    CHECK(served[0]==2&&served[1]==1&&served[2]==1);
    std::cout<<"PASS due-only WORLD priority, aging, and unchanged bulk budget\n";
}
