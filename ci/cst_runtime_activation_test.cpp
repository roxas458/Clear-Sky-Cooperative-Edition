#include "../src/cst_runtime_activation.hpp"
#include <cassert>
#include <iostream>

using namespace cst_runtime;
int main(){
    Config c{"lan_host","127.0.0.1","Host",std::string(64,'a')};
    Activation legacy;
    legacy.initialize(false,{});
    assert(legacy.permit({},false)&&legacy.phase()==Phase::Legacy&&!legacy.can_toggle());

    Activation runtime;
    runtime.initialize(true,c);
    assert(runtime.phase()==Phase::Armed&&runtime.can_toggle());
    assert(!runtime.permit(c,false));
    assert(runtime.toggle()&&runtime.phase()==Phase::Paused);
    assert(!runtime.permit(c,true));
    assert(runtime.toggle()&&runtime.phase()==Phase::Armed);
    assert(runtime.permit(c,true)&&runtime.phase()==Phase::Claimed);
    assert(!runtime.toggle());
    runtime.bridge_started();
    assert(runtime.phase()==Phase::Started&&!runtime.can_toggle());
    assert(runtime.permit(c,true)); // existing bridge lifecycle may reopen on level changes
    auto changed=c;changed.name="Other";
    assert(!runtime.permit(changed,true)&&runtime.phase()==Phase::Invalid);
    assert(!runtime.permit(c,true)&&!runtime.toggle());

    for(auto invalid:{Config{"normal",c.ip,c.name,c.ticket},Config{c.role,"1.2.3.",c.name,c.ticket},
        Config{c.role,c.ip,"Bad Name",c.ticket},Config{c.role,c.ip,c.name,"invalid"}}){
        Activation gate;gate.initialize(true,invalid);
        assert(gate.phase()==Phase::Invalid&&!gate.permit(invalid,true));
    }
    assert(valid(Config{"lan_guest","192.168.1.1","Guest",std::string(64,'b')}));
    for(auto ip:{"","0.0.0.0","255.255.255.255","01.2.3.4","1.2.3","1.2.3.","256.2.3.4","1.2.3.4.5"})assert(!valid_ipv4(ip));
    std::cout<<"PASS runtime activation: legacy compatibility, pause, claim, identity immutability and invalid input\n";
}
