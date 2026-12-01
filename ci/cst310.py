"""CST 0.31.0: shared-world foundation, native path priority, and coverage reports."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
for folder in (Path("engine"),root):
    copyfile("ci/cst_shared_world.hpp",folder/"cst_shared_world.hpp")
    # Prefer native navigation instead of repeated transforms at medium range.
    edit(folder/"cst_native_npc.hpp","d2>36.f && d2<=6400.f","d2>2.25f && d2<=6400.f")

edit(hook,'#include "cst_alife_expansion.hpp"','#include "cst_alife_expansion.hpp"\n#include "cst_shared_world.hpp"')
edit(hook,'    void expansion_frame(CLevel& level,CActor& actor,const char* map){',
    '''    cst_shared::Report shared_report;
    void expansion_frame(CLevel& level,CActor& actor,const char* map){''')
edit(hook,'        if(!replica.owner||replica.level!=map){roster.clear();expansion_gate.clear();return;}',
    '''        if(!world_role||world_role()!=1||!replica.owner||replica.level!=map){
            roster.clear();expansion_gate.clear();shared_report={};return;
        }''')
edit(hook,'        const auto matches=cst_exp::matches(replica.records,npc_local);',
    '''        shared_report=cst_shared::compare(replica.records,npc_local);
        const auto matches=cst_exp::matches(replica.records,npc_local);''')
edit(hook,'        if(!roster.owner){Msg("[CST A-Life] No current host roster");return;}',
    '''        if(!roster.owner){Msg("[CST A-Life] No current host roster");return;}
        Msg("[CST Shared World] %s",shared_report.detail().c_str());''')
edit(hook,'expansion_gate.clear();roster.clear();expanded_matched=',
    'expansion_gate.clear();roster.clear();shared_report={};expanded_matched=')
edit(hook,'            if(!cst_native::step(here,host,step)){',
    '''            // Do not repeatedly override an NPC's physics during protected AI.
            if(!npc->cst_can_follow()||npc->bfScriptAnimation()){++native_skipped;continue;}
            if(cst_native::follow_goal(here,host)||!cst_native::step(here,host,step)){''')
edit(hook,'            if(roster.owner)npc_hud+=" | squads "+std::to_string(roster.squads.size());',
    '''            if(roster.owner)npc_hud+=" | "+shared_report.summary();
            if(roster.owner)npc_hud+=" | squads "+std::to_string(roster.squads.size());''')
# Keep native networking, physics and animation upkeep while an idle lease
# temporarily suppresses the local decision planner. Never suppress scripted
# control or known enemies. The original lease expiry stays unchanged.
for path in (root/"CustomMonster.cpp",root/"ai/stalker/ai_stalker.cpp"):
    edit(path,'''    if (Remote() || cst_idle_lease_active())
    {
        m_dwLastUpdateTime = Device.dwTimeGlobal;
    }''','''    if (Remote())
    {
    }''')
    edit(path,'''        Level().AIStats.Think.Begin();
        if (GetScriptControl())''','''        Level().AIStats.Think.Begin();
        if (cst_idle_lease_active())
        {
            // Host idle lease: only suppress local decision making.
        }
        else if (GetScriptControl())''')
# A new enemy, scripted animation, or protected NPC immediately cancels
# the idle lease instead of waiting for the next network snapshot.
edit(root/"CustomMonster.cpp",'''        !g_Alive() || GetScriptControl() || animation_movement_controlled()){
        cst_idle_until=0;return false;''','''        !cst_can_follow() || bfScriptAnimation()){
        cst_idle_until=0;return false;''')
edit(hook,'            row("Use original Load Game after receipt.");',
    '''            row("Use original Load Game after receipt.");
            row("Shared world: start from one host checkpoint.");''')
edit(hook,'row("CLEAR SKY TOGETHER 0.30.0",','row("CLEAR SKY TOGETHER 0.31.0",')
edit(hook,"[CST 0.30.0] frame hook active:","[CST 0.31.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.30.0","0.31.0")
copyfile("ci/shared_world_test.cpp","tests/shared_world_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_world_test tests/shared_world_test.cpp)\nadd_test(NAME shared_world COMMAND cst_shared_world_test)\n")
old=Path("ci-runtime/CST_0.30.0_README.txt")
new=old.with_name("CST_0.31.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.30.0 - Alpha Milestone","0.31.0 - Shared World Foundation",1)+"""

Shared World Foundation: prefer native validated path goals for uniquely
matched existing NPCs at medium distance, preserve native update streams
during idle decision leases, report missing/extra/ambiguous/model/group/life
mismatches via cst_alife, and start from one host checkpoint.
No automatic NPC creation/removal, no full authority over scripted behavior
or offline simulation. Independent new games may create different NPCs.
The CST installer ZIP intentionally excludes generic OpenXRay patches and
fsgame.ltx. Preserve original Clear Sky resources; install the separate
Clear Sky compatibility gamedata as documented by OpenXRay.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.30.0","0.31.0")+
    "\n0.31.0: native NPC path priority, idle decision leases, shared world mismatch report (cst_alife). "
    "Start both clients from the same host checkpoint. No full authoritative A-Life yet.\n",encoding="utf-8")
copyfile("ci/SHARED_WORLD_GUIDE.md","ci-runtime/SHARED_WORLD_GUIDE.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.31.0 Shared World Foundation overlay applied")
