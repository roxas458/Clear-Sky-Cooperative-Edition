#include "../src/csce_server_browser.hpp"
#include <cassert>
#include <iostream>
using namespace csce_browser;
int main(){
    Info v{version,"story_01","Host","marsh","host_relay","ok",2,4,7},out;
    assert(decode(encode(v),out)&&out.available()&&out.checkpoint==7);
    v.players=4;assert(decode(encode(v),out)&&!out.available());
    v.players=2;v.build="0.38.0";assert(decode(encode(v),out)&&!out.compatible());
    v.build=version;v.disk="fault";assert(decode(encode(v),out)&&!out.available());
    assert(!decode("SERVERINFO 2 0.39.0 - - - awaiting_host 0 4 0 ok",out));
    assert(!decode("SERVERINFO 1 0.39.0 - - - awaiting_host 5 4 0 ok",out));
    assert(!decode("SERVERINFO 1 0.39.0 - - marsh awaiting_host 0 4 0 ok",out));
    assert(!decode("SERVERINFO 1 0.39.0 ../bad Host - awaiting_world 0 4 0 ok",out));
    assert(!decode("SERVERINFO 1 0.39.0 - - - awaiting_host 0 4 -1 ok",out));
    assert(!decode("SERVERINFO 1 0.39.0 - - - awaiting_host 0 4 18446744073709551616 ok",out));
    assert(!decode(encode(v)+" trailing",out));
    assert(!decode(std::string(513,'a'),out));
    v.build=version;v.disk="ok";v.players=2;
    assert(assess(false,false,false,v)==JoinState::InvalidAddress);
    assert(assess(true,false,false,v)==JoinState::NoConnection);
    assert(assess(true,true,false,v)==JoinState::NoProtocol);
    assert(assess(true,true,true,v)==JoinState::Ready);
    v.build="0.49.0";assert(assess(true,true,true,v)==JoinState::Incompatible);
    v.build=version;v.disk="fault";assert(assess(true,true,true,v)==JoinState::DiskFault);
    v.disk="ok";v.players=v.slots;assert(assess(true,true,true,v)==JoinState::Full);
    std::cout<<"PASS bounded server metadata, compatibility, capacity and join diagnostics\n";
}
