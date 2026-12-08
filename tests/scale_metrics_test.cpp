#include "../src/csce_scale_metrics.hpp"
#include <cassert>
#include <iostream>
int main(){
    csce_scale::Metrics m;
    {
        csce_scale::Connection a(m);
        {csce_scale::Connection b(m);
         assert(m.active==2&&m.peak_active==2&&m.accepted==2);}
        assert(m.active==1);
        m.request(10,"NETSAME",20);m.transmit(7,true);
        m.request(4,"ERR test",50);m.transmit(8,false);
        assert(m.requests==2&&m.received==16&&m.sent==8);
        assert(m.cache_hits==1&&m.errors==1&&m.send_failures==1);
        assert(m.processing_us==70&&m.peak_processing_us==50);
        assert(m.read(1,4)=="LOADINFO 1 1 4 1 2 2 2 16 8 1 1 1 70 50");
    }
    assert(m.active==0&&m.peak_active==2);
    std::cout<<"PASS transport metrics and scoped connection accounting\n";
}
