#include "../src/cst_runtime_activation.hpp"
#include "../upstream/src/xrGame/cst_hud_world.hpp"
#include <cassert>
#include <iostream>

using namespace cst_runtime;
int main(){
    CstHudWorld first;
    first.finish_load();
    if(first.ready())return 1;
    first.begin_load();first.finish_load();
    if(!first.ready())return 1;
    first.begin_reload();
    if(first.ready())return 1;
    first.finish_reload();
    if(!first.ready())return 1;
    first.begin_reload();first.stop();
    first.finish_reload();first.begin_load();first.finish_load();
    if(first.ready())return 1;
    CstHudWorld next;
    next.begin_load();next.finish_load();
    if(!next.ready())return 1;
    CstHudWorld pending;
    pending.begin_load();pending.stop();pending.finish_load();
    if(pending.ready())return 1;
    CstHudWorld::end_app();
    next.begin_reload();next.finish_reload();
    CstHudWorld late;
    late.begin_load();late.finish_load();
    if(next.ready()||late.ready())return 1;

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
    // Leaving the level invokes the existing bridge teardown. Explicitly
    // disconnecting at the menu is terminal for this isolated engine.
    Activation session;session.initialize(true,c);
    assert(session.permit(c,true));session.bridge_started();
    assert(!session.deactivate(true,true)&&session.phase()==Phase::Started);
    session.note_shutdown(true);
    assert(session.deactivate(false,true)&&session.phase()==Phase::Inactive);
    assert(session.deactivate(false,true)); // idempotent
    assert(!session.permit(c,true)&&!session.can_toggle()&&!session.can_deactivate());
    session.initialize(true,c);
    assert(session.phase()==Phase::Inactive); // no reuse of the consumed ticket
    assert(!session.deactivate(false,false)&&session.phase()==Phase::CleanupFault);
    assert(!legacy.deactivate(false,true)&&legacy.phase()==Phase::Legacy);

    Activation pre;pre.initialize(true,c);
    assert(pre.toggle()&&pre.deactivate(false,true)&&pre.blocked());
    Activation dirty;dirty.initialize(true,c);
    assert(!dirty.deactivate(false,false)&&dirty.phase()==Phase::CleanupFault);
    dirty.note_shutdown(true);
    assert(!dirty.deactivate(false,true)&&!dirty.permit(c,true));
    Activation unload;unload.initialize(true,c);unload.note_shutdown(false);
    assert(unload.phase()==Phase::CleanupFault&&!unload.deactivate(false,true));
    Activation env;env.initialize(true,c);assert(env.deactivate(false,true));
    env.environment_cleanup_failed();assert(env.phase()==Phase::CleanupFault&&env.blocked());

    // Build 87: both validated runtime roles keep background simulation
    // only during a live/armed cooperative activation.
    assert(!legacy.background_simulation());
    for(const char* role:{"lan_host","lan_guest"}){
        auto config=c;config.role=role;
        Activation bg;bg.initialize(true,config);
        assert(bg.background_simulation());
        assert(bg.toggle()&&!bg.background_simulation());
        assert(bg.toggle()&&bg.background_simulation());
        assert(bg.permit(config,true)&&bg.background_simulation());
        bg.bridge_started();assert(bg.background_simulation());
        assert(bg.deactivate(false,true)&&!bg.background_simulation());
    }
    assert(!runtime.background_simulation()); // invalid identity
    assert(!unload.background_simulation()); // cleanup fault
    assert(!env.background_simulation()); // environment cleanup fault
    Activation bad;bad.initialize(true,{});
    assert(!bad.background_simulation());

    std::cout<<"PASS runtime activation and deactivation: legacy, readiness, identity, clean teardown and restart lockout\n";
}
