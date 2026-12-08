#include "../src/csce_coop_menu_model.hpp"
#include <cassert>
#include <iostream>
using namespace csce_coop_menu;
int main(){
    Plan p;
    assert(plan(Mode::Create,"127.0.0.1","Host","story_01",4,p));
    assert(p.server=="127.0.0.1 27040 Host --campaign story_01 4");
    assert(p.worker=="host 127.0.0.1 --name Host --isolated-lan --visual --world");
    assert(plan(Mode::Resume,"192.168.1.2","Host","story_01",2,p));
    assert(plan(Mode::Join,"192.168.1.2","Guest","",0,p)&&p.server.empty());
    assert(p.worker=="guest 192.168.1.2 --name Guest --isolated-lan --visual --world");
    assert(native_sync_options(Mode::Join)==" --native-npc --zone-reconcile --entity-replication --interactions --doors");
    assert(native_sync_options(Mode::Create)==" --interactions");
    assert(native_sync_options(Mode::Resume)==" --interactions");
    assert(native_sync_options(Mode::Solo).empty());
    assert(!plan(Mode::Create,"0.0.0.0","Host","story_01",4,p));
    assert(!plan(Mode::Create,"127.0.0.1","Host","../story",4,p));
    assert(!plan(Mode::Create,"127.0.0.1","Host","story_01",5,p));
    assert(!plan(Mode::Join,"127.0.0.1","Guest --world","",0,p));
    assert(!plan(Mode::Join,"127.00.0.1","Guest","",0,p));
    assert(!plan(Mode::Join,"127.0.0.1 & echo","Guest","",0,p));
    assert(plan(Mode::Solo,"","","",0,p)&&p.worker=="--single"&&p.server.empty());
    std::cout<<"PASS menu launch plans, argument validation and isolated profiles\n";
}
