"""CST 0.64.3: AI authority."""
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
# Host-derived, revocable and mutually exclusive behavior grants for
# already confirmed ordinary NPCs. Existing script/local lab APIs remain.
for folder in (Path("engine"),root):
    copyfile("ci/cst_ai_authority.hpp",folder/"cst_ai_authority.hpp")
copyfile("ci/ai_authority_test.cpp","tests/ai_authority_test.cpp")
# The earlier binding overlay copies the revised pure confirmation policy.
monster_h=root/"CustomMonster.h"
monster=root/"CustomMonster.cpp"
move_h=root/"movement_manager.h"
follow=root/"cst_npc_follow.inc"
edit(monster_h,"    bool cst_host_idle();","    bool cst_host_idle(bool managed=false);\n    void cst_clear_idle(){cst_idle_until=0;cst_idle_epoch=0;}")
edit(monster_h,"    u32 cst_idle_until=0,cst_busy_until=0;","    u32 cst_idle_until=0,cst_busy_until=0;\n    u64 cst_idle_epoch=0;")
edit(monster,'#include "restricted_object.h"','#include "restricted_object.h"\n#include "cst_ai_authority.hpp"')
edit(monster,"    cst_idle_until=0;cst_busy_until=0;cst_pose_until=0;",
    "    cst_clear_idle();cst_busy_until=0;cst_pose_until=0;")
edit(monster,"    if(!cst_idle_until || s32(cst_idle_until-Device.dwTimeGlobal)<=0 ||",
    "    if(!cst_ai_authority::valid(cst_idle_epoch,cst_idle_until,Device.dwTimeGlobal) ||\n        (cst_idle_epoch&&(!cst_can_follow()||std::abs(movement().speed())>.15f)) ||")
edit(monster,"bool CCustomMonster::cst_host_idle(){","bool CCustomMonster::cst_host_idle(bool managed){\n    if(managed&&!cst_can_follow())return false;")
edit(monster,"    cst_idle_until=Device.dwTimeGlobal+1250;",
    """    if(managed)movement().cst_cancel_follow();
    cst_idle_epoch=managed?cst_ai_authority::current():0;
    cst_idle_until=Device.dwTimeGlobal+1250;""")
edit(move_h,"    bool cst_follow_active() const;","    bool cst_follow_active() const;\n    void cst_cancel_follow();")
edit(move_h,"    u32 m_cst_vertex=u32(-1), m_cst_local_vertex=u32(-1), m_cst_until=0;",
    "    u32 m_cst_vertex=u32(-1), m_cst_local_vertex=u32(-1), m_cst_until=0;\n    u64 m_cst_epoch=0;")
edit(follow,"bool CMovementManager::cst_follow(u32 vertex)",'#include "cst_ai_authority.hpp"\nbool CMovementManager::cst_follow(u32 vertex)')
edit(follow,"    m_cst_until = Device.dwTimeGlobal + 1500;",
    """    object().cst_clear_idle();
    m_cst_epoch = cst_ai_authority::current();
    m_cst_until = Device.dwTimeGlobal + 1500;""")
edit(follow,"    if (s32(m_cst_until-Device.dwTimeGlobal)>0 && m_path_type==MovementManager::ePathTypeLevelPath &&",
    "    if (cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal) && m_path_type==MovementManager::ePathTypeLevelPath &&")
edit(follow,"    const bool restore = level_dest_vertex_id()==m_cst_vertex;",
    "    const bool restore = m_path_type==MovementManager::ePathTypeLevelPath && level_dest_vertex_id()==m_cst_vertex;")
edit(follow,"    m_cst_vertex = u32(-1);","    m_cst_vertex = u32(-1);\n    m_cst_epoch = 0;")
edit(root/"movement_manager.cpp",'return m_cst_vertex!=u32(-1)&&s32(m_cst_until-Device.dwTimeGlobal)>0&&m_path_type==ePathTypeLevelPath;',
    'return m_cst_vertex!=u32(-1)&&cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)&&m_path_type==ePathTypeLevelPath;')
with follow.open("a",encoding="utf-8") as f:
    f.write("""
void CMovementManager::cst_cancel_follow()
{
    m_cst_until=Device.dwTimeGlobal;
    cst_expire_follow();
}
""")
edit(hook,'        if(!native_gate.accept(replica.owner,replica.revision,map))return;',
    '''        if(!native_gate.accept(replica.owner,replica.revision,map))return;
        // A missing, ambiguous or newly excluded NPC gets no fresh grant.
        cst_ai_authority::revoke();''')
edit(hook,'npc_bindings.clear();','cst_ai_authority::revoke();npc_bindings.clear();',3)
edit(hook,'            if(cst_exp::idle_lease(here,host)&&npc->cst_host_idle())++npc_idle_applied;',
    '''            // Hold and route are mutually exclusive. Two distinct
            // consecutive settled host observations authorize a hold.
            if(confirmed.stationary.count(match.host_id)&&cst_exp::idle_lease(here,host)&&npc->cst_host_idle(true)){
                ++npc_idle_applied;continue;
            }''')
edit(hook,'                npc_hud+=" HP "+std::to_string(npc_health_applied)+" idle "+std::to_string(npc_idle_applied)+" life "+std::to_string(npc_life_applied);',
    '''                npc_hud+=" HP "+std::to_string(npc_health_applied)+" hold "+std::to_string(npc_idle_applied)+" life "+std::to_string(npc_life_applied);
                npc_hud+=" | host AI leases";''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_ai_authority_test tests/ai_authority_test.cpp)\nadd_test(NAME ai_authority COMMAND cst_ai_authority_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.2"','version="0.64.3"')
edit("src/cst_coop_menu.cpp","0.64.2","0.64.3",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.2",','row("CLEAR SKY TOGETHER 0.64.3",')
edit(hook,"[CST 0.64.2] frame hook active:","[CST 0.64.3] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.2","0.64.3")
old=Path("ci-runtime/CST_0.64.2_README.txt")
new=old.with_name("CST_0.64.3_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.2 - Native Entity Replication","0.64.3 - AI Authority",1)+"""

AI Authority: host-derived exclusive hold/path leases for confirmed
ordinary NPCs, consecutive settled observations and generation-based
revocation on new snapshots, unload and loss of authority.
No centralized combat or full AI ownership. See AI_AUTHORITY_0643.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.2","0.64.3")+
    "\n0.64.3: временные команды покоя и навигации от хоста, отзыв устаревших команд и возврат к локальному поведению.\n",encoding="utf-8")
copyfile("ci/AI_AUTHORITY_0643.md","ci-runtime/AI_AUTHORITY_0643.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.3 AI Authority overlay applied")
