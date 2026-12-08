"""CST 0.64.2: native entity replication."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
gui=Path("src/cst_coop_menu.cpp")
menu=root/"ui/UIMMShniaga.cpp"
header=root/"ui/UIMMShniaga.h"
# First native creation path: deliberately limited to offline, standalone
# mutants in the opt-in isolated guest profile.
for folder in (Path("engine"),root):
    copyfile("ci/cst_entity_replication.hpp",folder/"cst_entity_replication.hpp")
copyfile("ci/cst_entity_engine.inc",root/"cst_entity_engine.inc")
copyfile("ci/entity_replication_test.cpp","tests/entity_replication_test.cpp")
# The native factory validates the requested class BEFORE allocating an ID
# and registers the canonical host name through the normal A-Life path.
edit(root/"alife_simulator_base.h",
    "GameGraph::_GRAPH_ID game_vertex_id, u16 parent_id, bool registration = true);",
    "GameGraph::_GRAPH_ID game_vertex_id, u16 parent_id, bool registration = true,\n        LPCSTR cst_name = nullptr, unsigned cst_team = 255);")
edit(root/"alife_simulator_base.cpp",'#include "alife_simulator_base.h"',
    '#include "alife_simulator_base.h"\n#include "xrServer_Objects_ALife_Monsters.h"')
edit(root/"alife_simulator_base.cpp",
    "GameGraph::_GRAPH_ID game_vertex_id, u16 parent_id, bool registration)\n{",
    "GameGraph::_GRAPH_ID game_vertex_id, u16 parent_id, bool registration, LPCSTR cst_name, unsigned cst_team)\n{")
edit(root/"alife_simulator_base.cpp",'    R_ASSERT3(abstract, "Cannot find item with section", section);',
    '''    R_ASSERT3(abstract, "Cannot find item with section", section);
    if(cst_name){
        auto* m=smart_cast<CSE_ALifeMonsterAbstract*>(abstract);
        if(!registration||parent_id!=u16(-1)||!m||!smart_cast<CSE_ALifeMonsterBase*>(m)||
           smart_cast<CSE_ALifeHumanAbstract*>(m)||m->m_story_id!=ALife::_STORY_ID(-1)||
           m->m_group_id!=ALife::_OBJECT_ID(-1)||m->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)||
           !m->children.empty()||m->s_team!=cst_team||!m->used_ai_locations()||
           !m->move_offline()||!m->interactive()){
            F_entity_Destroy(abstract);return nullptr;
        }
    }''')
edit(root/"alife_simulator_base.cpp",'    abstract->set_name_replace(s_name_replace);',
    '    abstract->set_name_replace(cst_name?cst_name:s_name_replace);')
# All mutations use the existing scheduler-side mailbox. Keep the extra
# parameter optional for the legacy callers.
mailbox=root/"cst_zone_mailbox.hpp"
edit(mailbox,'    bool reconcile=false;','    bool reconcile=false,entities=false;')
edit(mailbox,'bool enabled,const Snapshot& snap){','bool enabled,const Snapshot& snap,bool entity_enabled=false){')
edit(mailbox,'if(role!=r||map!=m||reconcile!=enabled||remote.owner!=snap.owner||',
    'if(role!=r||map!=m||reconcile!=enabled||entities!=entity_enabled||remote.owner!=snap.owner||')
edit(mailbox,'role=r;map=m;reconcile=enabled;remote=snap;','role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;')
edit(mailbox,'++generation;role=0;map.clear();','++generation;role=0;entities=false;map.clear();')
edit(mailbox,'std::string map;Snapshot remote;};','std::string map;Snapshot remote;bool entities=false;};')
edit(mailbox,'return {role,reconcile,generation,map,remote};','return {role,reconcile,generation,map,remote,entities};')
edit(mailbox,'reconcile==r.reconcile&&Clock::now()','reconcile==r.reconcile&&entities==r.entities&&Clock::now()')
edit(mailbox,'if(generation==r.gen&&role==r.role&&map==r.map){','if(generation==r.gen&&role==r.role&&map==r.map&&entities==r.entities){')
zone=root/"cst_zone_engine.hpp"
edit(zone,'#include "cst_zone_mailbox.hpp"','#include "cst_zone_mailbox.hpp"\n#include "cst_entity_replication.hpp"')
edit(zone,'void cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry,const CALifeGraphRegistry& graph_registry)',
    '#include "cst_entity_engine.inc"\nvoid cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry,const CALifeGraphRegistry& graph_registry)')
# Do not traverse or dereference old candidate pointers after a registry mutation.
edit(zone,'    unsigned corrected=0;\n    if(request.reconcile',
    '''    const unsigned entity_changes=cst_entity_update(manager,registry,request,census,rows);
    if(entity_changes){
        tracker.clear();history.clear();
        cst_zone::mailbox.publish(request,{},entity_changes);
        return;
    }
    unsigned corrected=0;
    if(request.reconcile''')
edit(hook,'    bool zone_reconcile=false;','    bool zone_reconcile=false,entity_replication=false;')
edit(hook,'zone_reconcile=false;reset_zone_view();','zone_reconcile=false;entity_replication=false;reset_zone_view();')
edit(hook,'        zone_reconcile=env("CST_ZONE_RECONCILE")=="1";',
    '        zone_reconcile=env("CST_ZONE_RECONCILE")=="1";\n        entity_replication=env("CST_ENTITY_REPLICATION")=="1";')
edit(hook,'cst_zone::mailbox.configure(role,map,role==1&&zone_reconcile,snapshot);',
    'cst_zone::mailbox.configure(role,map,role==1&&zone_reconcile,snapshot,role==1&&zone_reconcile&&native_npc&&entity_replication);')
edit(header,'    bool m_cst_native_npc=true;','    bool m_cst_native_npc=true;\n    bool m_cst_entity_replication=false;')
worker=Path("src/cst_launcher.cpp")
edit(worker,'life_sync=false,busy_sync=false,zone_reconcile=false;',
    'life_sync=false,busy_sync=false,zone_reconcile=false,entity_replication=false;')
edit(worker,'else if(arg==L"--zone-reconcile") zone_reconcile=true;',
    'else if(arg==L"--zone-reconcile") zone_reconcile=true;\n            else if(arg==L"--entity-replication") entity_replication=true;')
edit(worker,'        setvar(L"CST_ZONE_RECONCILE",zone_reconcile&&!host?L"1":L"0");',
    '''        if(entity_replication&&(!isolated_lan||host||!native_npc||!zone_reconcile))
            throw std::runtime_error("Entity replication requires an isolated LAN guest with native NPC sync");
        setvar(L"CST_ENTITY_REPLICATION",entity_replication?L"1":L"0");
        setvar(L"CST_ZONE_RECONCILE",zone_reconcile&&!host?L"1":L"0");''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_entity_replication_test tests/entity_replication_test.cpp)\nadd_test(NAME entity_replication COMMAND cst_entity_replication_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.1"','version="0.64.2"')
edit("src/cst_coop_menu.cpp","0.64.1","0.64.2",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.1",','row("CLEAR SKY TOGETHER 0.64.2",')
edit(hook,"[CST 0.64.1] frame hook active:","[CST 0.64.2] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.1","0.64.2")
old=Path("ci-runtime/CST_0.64.1_README.txt")
new=old.with_name("CST_0.64.2_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.1 - World Convergence","0.64.2 - Native Entity Replication",1)+"""

Native Entity Replication: opt-in native factory creation and withdrawal
of process-owned standalone offline mutant replicas on matching graphs.
Existing NPC sync stays ON by default; entity creation is a separate test.
No full online NPC spawning or centralized AI. See NATIVE_ENTITY_REPLICATION_0642.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.1","0.64.2")+
    "\n0.64.2: экспериментальное создание и удаление собственных реплик одиночных офлайн-мутантов через нативный A-Life.\n",encoding="utf-8")
copyfile("ci/NATIVE_ENTITY_REPLICATION_0642.md","ci-runtime/NATIVE_ENTITY_REPLICATION_0642.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.2 Native Entity Replication overlay applied")
