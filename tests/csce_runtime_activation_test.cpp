#include "../src/csce_runtime_activation.hpp"
#include "../upstream/src/xrGame/csce_hud_world.hpp"
#include <cassert>
#include <iostream>

using namespace csce_runtime;
int main(){
    // Keep readiness gated on the newly spawned native actor after reload.
    CstHudWorld first;
    first.finish_load();
    if(first.ready())return 1;
    first.begin_load();
    if(first.ready()||!first.replication_blocked())return 1;
    first.finish_load();
    if(!first.ready()||first.replication_blocked())return 1;
    first.begin_reload();
    if(first.ready()||!first.replication_blocked()||first.observe_actor(true,1))return 1;
    first.finish_reload();
    if(first.ready()||!first.replication_blocked())return 1;
    if(first.observe_actor(false,0)||first.ready()||!first.replication_blocked())return 1;
    if(!first.observe_actor(true,1)||!first.ready()||first.replication_blocked())return 1;
    if(first.observe_actor(true,1))return 1;

    // A second reload supersedes the pending actor observation.
    first.begin_reload();first.finish_reload();
    first.begin_reload();
    if(first.observe_actor(true,1)||first.ready()||!first.replication_blocked())return 1;
    first.finish_reload();
    if(first.ready()||!first.replication_blocked()||first.observe_actor(false,0))return 1;
    if(!first.observe_actor(true,1)||!first.ready()||first.replication_blocked())return 1;

    first.begin_reload();first.stop();
    first.finish_reload();first.begin_load();first.finish_load();
    if(first.observe_actor(true,1)||first.ready()||!first.replication_blocked())return 1;
    CstHudWorld next;
    next.begin_load();next.finish_load();
    if(!next.ready()||next.replication_blocked())return 1;
    CstHudWorld pending;
    pending.begin_load();pending.stop();pending.finish_load();
    if(pending.observe_actor(true,1)||pending.ready()||!pending.replication_blocked())return 1;
    CstHudWorld stopped_waiting;
    stopped_waiting.begin_load();stopped_waiting.finish_load();
    stopped_waiting.begin_reload();stopped_waiting.finish_reload();stopped_waiting.stop();
    if(stopped_waiting.observe_actor(true,1)||stopped_waiting.ready()||!stopped_waiting.replication_blocked())return 1;
    CstHudWorld ending_waiting;
    ending_waiting.begin_load();ending_waiting.finish_load();
    ending_waiting.begin_reload();ending_waiting.finish_reload();
    CstHudWorld::end_app();
    next.begin_reload();next.finish_reload();
    CstHudWorld late;
    late.begin_load();late.finish_load();
    if(next.observe_actor(true,1)||ending_waiting.observe_actor(true,1)||late.observe_actor(true,1))return 1;
    if(next.ready()||ending_waiting.ready()||late.ready())return 1;
    if(!next.replication_blocked()||!ending_waiting.replication_blocked()||!late.replication_blocked())return 1;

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

    std::cout<<"PASS runtime activation and deactivation: legacy, readiness, identity, clean teardown and restart lockout\n";
}
