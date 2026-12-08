#include "csce_animation_recovery.hpp"
#include <iostream>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
    using namespace csce_animation_recovery;
    Retry retry;
    CHECK(!retry.pending()&&!retry.due(0));
    retry.result(10.,false);CHECK(retry.pending());
    for(unsigned i=0;i<250;++i)CHECK(!retry.due(10.+i*.001));
    CHECK(retry.due(10.25));
    retry.result(10.25,false);CHECK(!retry.due(10.49)&&retry.due(10.5));
    retry.result(10.5,true);CHECK(!retry.pending()&&!retry.due(100.));
    retry.result(11.,false);CHECK(!retry.due(std::numeric_limits<double>::quiet_NaN()));
    retry.clear();CHECK(!retry.pending());
    unsigned calls=0;
    CHECK(play_parts(4,[&](unsigned part){++calls;return part==1;}));
    CHECK(calls==4);
    calls=0;CHECK(!play_parts(4,[&](unsigned){++calls;return false;}));CHECK(calls==4);
    calls=0;CHECK(play_parts(4,[&](unsigned){++calls;return true;}));CHECK(calls==4);
    CHECK(!play_parts(0,[](unsigned){return true;}));
    std::cout<<"PASS bounded retry, recovery, reset and per-part playback results\n";
}
