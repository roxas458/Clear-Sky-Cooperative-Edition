"""CST 0.15.1: experimental reconciliation of real loaded NPCs, not proxies."""
from pathlib import Path
import shutil

def edit(path,replacements):
    p=Path(path);s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: expected one anchor, found {s.count(old)}: {old[:100]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

root=Path("upstream/src/xrGame")
for folder in (Path("engine"),root):
    shutil.copyfile("ci/cst_native_npc.hpp",folder/"cst_native_npc.hpp")
edit("CMakeLists.txt",[("VERSION 0.15.0","VERSION 0.15.1")])
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_npc_test tests/native_npc_test.cpp)\nadd_test(NAME native_npc_reconciliation COMMAND cst_native_npc_test)\n")
edit("src/server.cpp",[("Clear Sky Together 0.15.0 |","Clear Sky Together 0.15.1 |")])
# The native NPC movement path is based on the engine's own SetNpcPosition.
# Unlike that script API, this one refuses to cancel animation movement.
edit(root/"CustomMonster.h",[
    ("    virtual void ForceTransform(Fmatrix const& m);","    virtual void ForceTransform(Fmatrix const& m);\n    bool cst_reconcile_position(const Fvector& target);"),
])
edit(root/"CustomMonster.cpp",[
    ('#include "movement_manager.h"','#include "movement_manager.h"\n#include "restricted_object.h"'),
    ('void CCustomMonster::ForceTransform(const Fmatrix& m)','''bool CCustomMonster::cst_reconcile_position(const Fvector& target)
{
    if (!IsGameTypeSingle() || !g_Alive() || GetTmpPreDestroy() || H_Parent() ||
        !getEnabled() || !m_movement_manager || GetScriptControl() ||
        animation_movement_controlled() || !_valid(target))
        return false;
    auto* physics = character_physics_support();
    if (!physics || physics->is_interactive_motion() || !physics->movement() ||
        !physics->movement()->CharacterExist())
        return false;
    const auto distance = Position().distance_to_sqr(target);
    if (distance < .0001f || distance > .81f ||
        std::abs(target.y-Position().y) > .6f || !ai().get_level_graph())
        return false;
    const auto& graph = ai().level_graph();
    const auto vertex = graph.vertex_id(target);
    if (!graph.valid_vertex_id(vertex) || !graph.inside(vertex,target) ||
        !movement().restrictions().accessible(target))
        return false;
    Fmatrix transform = XFORM();
    transform.c = target;
    movement().detail().make_inactual();
    ForceTransform(transform);
    return true;
}

void CCustomMonster::ForceTransform(const Fmatrix& m)'''),
])
edit(root/"cst_engine_hook.hpp",[
    ('#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_native_npc.hpp"\n#include "CustomMonster.h"'),
    ('[CST 0.15.0] frame hook active:','[CST 0.15.1] frame hook active:'),
    ('    std::string npc_hud;','''    std::string npc_hud;
    bool native_npc=false;
    cst_native::Gate native_gate;
    unsigned native_applied=0,native_matched=0,native_skipped=0;
    void reconcile_npcs(CLevel& level,CActor& actor,const char* map){
        if(!native_npc||!world_role||world_role()!=1||!replica.owner||replica.level!=map)return;
        if(!native_gate.accept(replica.owner,replica.revision,map))return;
        const auto matches=cst_native::match(replica.records,npc_local);
        native_applied=0;native_matched=(unsigned)matches.size();native_skipped=0;
        for(const auto& match:matches){
            const auto& host=replica.records.at(match.host_id);
            auto* object=level.Objects.net_Find(u16(match.local_id-1));
            auto* npc=smart_cast<CCustomMonster*>(object);
            if(!npc||smart_cast<CActor*>(object)||!npc->g_Alive()||npc->GetTmpPreDestroy()||npc->H_Parent()){
                ++native_skipped;continue;
            }
            const auto here=describe(*npc,map);
            cst_native::Step step;
            if(!cst_native::step(here,host,step))continue;
            Fvector target;target.set(step.x,step.y,step.z);
            const auto& player=actor.Position();
            if(npc->Position().distance_to_sqr(player)>70.f*70.f||target.distance_to_sqr(player)<2.25f){
                ++native_skipped;continue;
            }
            if(npc->cst_reconcile_position(target))++native_applied;
            else ++native_skipped;
        }
        Msg("[CST native NPC] host=%u revision=%llu matched=%u corrected=%u skipped=%u",
            replica.owner,(unsigned long long)replica.revision,native_matched,native_applied,native_skipped);
    }'''),
    ('npc_scan={}; npc_hud.clear(); }','npc_scan={}; npc_hud.clear(); native_gate.clear();native_applied=native_matched=native_skipped=0; }'),
    ('npc_visuals=false; npc_profiles={};','npc_visuals=false; native_npc=false; npc_profiles={};'),
    ('        Msg("[CST] network bridge started");','''        native_npc=env("CST_NATIVE_NPC")=="1";
        Msg("[CST] native NPC position reconciliation=%d",native_npc?1:0);
        Msg("[CST] network bridge started");'''),
    ('            unsigned matched=0,ambiguous=0,diverged=0,dead=0,humans=0,mutants=0;','''            if(!poses.empty())reconcile_npcs(level,actor,map);
            else {native_applied=native_matched=native_skipped=0;}
            unsigned matched=0,ambiguous=0,diverged=0,dead=0,humans=0,mutants=0;'''),
    ('            npc_hud=" | A-Life: "+std::to_string(poses.size())+" live / "+std::to_string(matched)+" matched";','''            npc_hud=" | A-Life: "+std::to_string(poses.size())+" live / "+std::to_string(matched)+" matched";
            if(native_npc)npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);'''),
    ('        if(!npc_visuals){npc_proxies.clear();npc_live_profiles.clear();return;}','''        // Native test must not hide a matching failure behind a render-only proxy.
        if(!npc_visuals||native_npc){npc_proxies.clear();npc_live_profiles.clear();return;}'''),
])
edit("src/cst_launcher.cpp",[
    ("[CST 0.15.0]","[CST 0.15.1]"),
    ("interactions=false, doors=false, no_world=false;","interactions=false, doors=false, no_world=false, native_npc=false;"),
    ('else if(arg==L"--no-world") no_world=true;','else if(arg==L"--no-world") no_world=true;\n            else if(arg==L"--native-npc") native_npc=true;'),
    ('if(interactions&&!local)throw','if(native_npc&&!local)throw std::runtime_error("Native NPC sync requires isolated local profiles");\n        if(interactions&&!local)throw'),
    ('        setvar(L"CST_INTERACTIONS",interactions?L"1":L"0");','        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");\n        setvar(L"CST_INTERACTIONS",interactions?L"1":L"0");'),
])
edit("src/cst_gui.cpp",[
    ("CLEAR SKY TOGETHER  /  0.15.0","CLEAR SKY TOGETHER  /  0.15.1"),
    ("CST_Launcher_015","CST_Launcher_0151"),("CSTLauncher015","CSTLauncher0151"),
    ("INTERACT, DOORS, PLAY","INTERACT, DOORS, NATIVE_NPC, PLAY"),
    ("interact,doors,play,stop_button,status;","interact,doors,native_npc,play,stop_button,status;"),
    ('    if(local&&checked(npc))s+=L" --living";','    if(local&&checked(npc)&&!checked(native_npc))s+=L" --living";\n    if(local&&checked(native_npc))s+=L" --native-npc";'),
    ("for(HWND w:{world,npc,inv,interact,doors})","for(HWND w:{world,npc,inv,interact,doors,native_npc})"),
    ("15,185,522,225","15,185,522,257"),
    ("        set(visual,true);set(world,true);set(interact,true);",'''        native_npc=control(L"BUTTON",L"Native NPC position sync (experimental; replaces previews)",BS_AUTOCHECKBOX|WS_TABSTOP,30,400,485,26,NATIVE_NPC);
        set(visual,true);set(world,true);set(interact,true);'''),
    ("22,425,247,40,PLAY","22,457,247,40,PLAY"),
    ("280,425,249,40,STOP","280,457,249,40,STOP"),
    ("22,477,507,30,FOLDER","22,509,507,30,FOLDER"),
    ("22,521,507,60,STATUS","22,553,507,60,STATUS"),
    ("570,630,nullptr","570,662,nullptr"),
])
for path in ("tests/session_test.py","tests/living_wire_test.py","tests/inventory_test.py","tests/interactions_test.py","tests/story_test.py"):
    edit(path,[("Clear Sky Together 0.15.0","Clear Sky Together 0.15.1")])
shutil.copyfile("ci/native_npc_test.cpp","tests/native_npc_test.cpp")
runtime=Path("ci-runtime")
readme=runtime/"CST_0.15.0_README.txt"
s=readme.read_text(encoding="utf-8").replace("0.15.0 - Story Together","0.15.1 - Unified A-Life (native position experiment)")
s+="""

Native NPC position sync is an experimental isolated LOCAL test option (off
by default). On guest it reconciles actual already spawned CCustomMonster
objects, including supported stalkers/mutants, toward host positions. It
requires unique matching section/name or story ID, group, model and level
on both clients. Both must be alive. Same-ID-only, ambiguous or missing
objects are never moved. Each fresh revision can apply at most a 0.8m
correction, only for initial divergence 0.45-6m and vertical difference
at most 0.6m. The engine's nav restrictions and physics/controller checks
must pass; script-controlled or animation-controlled NPCs are skipped.
No corrections near the local player. Render-only NPC previews are disabled
while this option is enabled. HUD native corrected/matched counts and
[CST native NPC] log lines report actual correction attempts.

This is NOT unified AI, shared combat, health/death application or offline
A-Life. Native guest AI continues independently. No spawning, deletion,
forced quest changes or save transfer. Back up both saves before enabling.
Use the same save/level in both clients to maximize matching. Test a normal
NPC and compare positions with option off/on. Turn it off if movement
jitters, NPCs become stuck, or the game crashes. Build and automated
policy tests do not prove engine behavior in a running game.
"""
(runtime/"CST_0.15.1_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.15.1 native NPC reconciliation overlay applied")
