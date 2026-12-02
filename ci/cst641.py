"""CST 0.64.1: world convergence."""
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
# Reuse the guarded native state methods already present in OpenXRay.
# No guessed spawn, deletion, resurrection or script-controlled NPC changes.
edit(hook,'    unsigned npc_pending=0,npc_unmatched=0,npc_excluded=0;',
    '    unsigned npc_pending=0,npc_unmatched=0,npc_excluded=0;\n    unsigned npc_health_applied=0,npc_idle_applied=0,npc_life_applied=0;')
edit(hook,'        native_applied=0;native_matched=(unsigned)matches.size();native_skipped=0;',
    '        native_applied=0;native_matched=(unsigned)matches.size();native_skipped=0;\n        npc_health_applied=npc_idle_applied=npc_life_applied=0;')
edit(hook,'            if(!cst_npc_binding::eligible(here,host)||!npc->cst_can_follow()){++native_skipped;continue;}',
    '''            if(!cst_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){++native_skipped;continue;}
            // Confirmations distinguish host life transitions and reject gaps.
            // Reuse existing native APIs only for this uniquely bound object.
            if(!host.alive){
                if(cst_exp::life_event(here,host)&&npc->cst_apply_life_end())++npc_life_applied;
                else ++native_skipped;
                continue;
            }
            float target_health=0.f;
            if(cst_exp::health_target(here,host,target_health)&&npc->cst_apply_health(target_health))++npc_health_applied;
            if(cst_exp::idle_lease(here,host)&&npc->cst_host_idle())++npc_idle_applied;''')
edit(hook,'            if(!poses.empty())reconcile_npcs(level,actor,map);',
    '            if(!replica.records.empty())reconcile_npcs(level,actor,map);')
edit(hook,'npc_pending=npc_unmatched=npc_excluded=0;', 
    'npc_pending=npc_unmatched=npc_excluded=npc_health_applied=npc_idle_applied=npc_life_applied=0;',3)
edit(hook,'                npc_hud+=" pending "+std::to_string(npc_pending)+" unmatched "+std::to_string(npc_unmatched)+" excluded "+std::to_string(npc_excluded);',
    '''                npc_hud+=" pending "+std::to_string(npc_pending)+" unmatched "+std::to_string(npc_unmatched)+" excluded "+std::to_string(npc_excluded);
                npc_hud+=" HP "+std::to_string(npc_health_applied)+" idle "+std::to_string(npc_idle_applied)+" life "+std::to_string(npc_life_applied);''')
# The previous zone path already checks matching graph GUID, two consecutive
# snapshots, adjacency, accessibility, registry membership and free movement.
# Permit only this restricted offline experiment alongside the native mode
# in isolated LAN guest profiles. Keep every other historical LAN restriction.
worker=Path("src/cst_launcher.cpp")
edit(worker,'if(zone_reconcile&&!local)throw',
    'if(zone_reconcile&&!local&&!(isolated_lan&&native_npc))throw')
edit(worker,'if(isolated_lan&&(life_sync||health_sync||host_idle||busy_sync||zone_reconcile||doors||inventory_lab||living))',
    'if(isolated_lan&&(life_sync||health_sync||host_idle||busy_sync||(zone_reconcile&&!native_npc)||doors||inventory_lab||living))')
# Do not run offline movement on the host. Existing worker sets the zone
# env flag only for the guest; the menu helper requests it only with NPC sync.
edit("src/cst_server_browser.hpp",'version="0.64.0"','version="0.64.1"')
edit("src/cst_coop_menu.cpp","0.64.0","0.64.1",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.0",','row("CLEAR SKY TOGETHER 0.64.1",')
edit(hook,"[CST 0.64.0] frame hook active:","[CST 0.64.1] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.0","0.64.1")
old=Path("ci-runtime/CST_0.64.0_README.txt")
new=old.with_name("CST_0.64.1_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.0 - Shared A-Life","0.64.1 - World Convergence",1)+"""

World Convergence: confirmed native NPC health, idle and limited
mutant life state plus the existing guarded offline graph correction.
Default native-menu NPC sync enables these experiments on isolated guests.
No full native entity spawning or authoritative AI yet. See WORLD_CONVERGENCE_0641.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.0","0.64.1")+
    "\n0.64.1: расширение синхронизации существующих NPC: состояние здоровья, покой и ограниченные изменения жизненного состояния мутантов, смежные офлайн-перемещения.\n",encoding="utf-8")
copyfile("ci/WORLD_CONVERGENCE_0641.md","ci-runtime/WORLD_CONVERGENCE_0641.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.1 World Convergence overlay applied")
