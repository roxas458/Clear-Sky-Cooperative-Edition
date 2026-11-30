"""CST 0.15.5: experimental host idle authority, native health/life, busy NPCs, roster."""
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
for folder in (Path("src"),Path("engine"),root):
    edit(folder/"cst_npc_detail.hpp",[
        ('    float yaw=0,health=0;','    float yaw=0,health=0;\n    bool extended=false;\n    unsigned squad=0,subgroup=0,flags=0;\n    float speed=0;'),
        ('d.health>=0&&d.health<=1);','d.health>=0&&d.health<=1&&(!d.extended||(d.squad<=255&&d.subgroup<=255&&d.flags<=15&&std::isfinite(d.speed)&&d.speed>=0&&d.speed<=100)));'),
        ('    if(!valid(d)||!(in>>std::ws).eof())return false;','''    in>>std::ws;
    if(!in.eof()){
        std::string extra;
        if(!(in>>extra>>d.squad>>d.subgroup>>d.flags>>d.speed)||extra!="X")return false;
        d.extended=true;
    }
    if(!valid(d)||!(in>>std::ws).eof())return false;'''),
        ('<<d.yaw<<\' \'<<d.health;','<<d.yaw<<\' \'<<d.health;\n    if(d.present&&d.extended)out<<" X "<<d.squad<<\' \'<<d.subgroup<<\' \'<<d.flags<<\' \'<<d.speed;'),
        ('a.health==b.health;','a.health==b.health&&a.extended==b.extended&&a.squad==b.squad&&a.subgroup==b.subgroup&&a.flags==b.flags&&a.speed==b.speed;'),
    ])
for folder in (Path("engine"),root):
    shutil.copyfile("ci/cst_alife_expansion.hpp",folder/"cst_alife_expansion.hpp")
edit("CMakeLists.txt",[("VERSION 0.15.1","VERSION 0.15.5")])
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_expansion_test tests/expansion_test.cpp)\nadd_test(NAME alife_expansion COMMAND cst_expansion_test)\n")
edit("src/server.cpp",[("Clear Sky Together 0.15.1 |","Clear Sky Together 0.15.5 |")])
edit(root/"CustomMonster.h",[
    ('    bool cst_reconcile_position(const Fvector& target);','''    bool cst_reconcile_position(const Fvector& target);
    bool cst_idle_lease_active();
    bool cst_busy_lease_active() const;
    bool cst_host_idle();
    bool cst_apply_health(float health);
    bool cst_apply_life_end();
    void cst_set_busy(bool busy);
    void cst_clear_leases();
private:
    u32 cst_idle_until=0,cst_busy_until=0;
public:'''),
])
edit(root/"CustomMonster.cpp",[
    ('#include "restricted_object.h"','#include "restricted_object.h"\n#include "InventoryOwner.h"'),
    ('void CCustomMonster::reinit()\n{','void CCustomMonster::reinit()\n{\n    cst_clear_leases();'),
    ('void CCustomMonster::net_Destroy()\n{','void CCustomMonster::net_Destroy()\n{\n    cst_clear_leases();'),
    ('    if (Remote())\n    {\n    }\n    else\n    {\n        // here is monster AI call','''    if (Remote() || cst_idle_lease_active())
    {
        m_dwLastUpdateTime = Device.dwTimeGlobal;
    }
    else
    {
        // here is monster AI call'''),
    ('bool CCustomMonster::cst_reconcile_position(const Fvector& target)','''void CCustomMonster::cst_clear_leases(){cst_idle_until=0;cst_busy_until=0;}
bool CCustomMonster::cst_busy_lease_active() const {
    return cst_busy_until && s32(cst_busy_until-Device.dwTimeGlobal)>0;
}
void CCustomMonster::cst_set_busy(bool busy){
    cst_busy_until=busy?Device.dwTimeGlobal+1250:0;
}
bool CCustomMonster::cst_idle_lease_active(){
    if(!cst_idle_until || s32(cst_idle_until-Device.dwTimeGlobal)<=0 ||
        !g_Alive() || GetScriptControl() || animation_movement_controlled()){
        cst_idle_until=0;return false;
    }
    if(auto* owner=smart_cast<CInventoryOwner*>(this))
        if(owner->IsTalking()||owner->IsTrading()){cst_idle_until=0;return false;}
    return true;
}
bool CCustomMonster::cst_host_idle(){
    if(!IsGameTypeSingle()||!g_Alive()||GetTmpPreDestroy()||H_Parent()||
        !m_movement_manager||GetScriptControl()||animation_movement_controlled()||
        std::abs(movement().speed())>.15f)return false;
    if(auto* owner=smart_cast<CInventoryOwner*>(this))
        if(owner->IsTalking()||owner->IsTrading())return false;
    cst_idle_until=Device.dwTimeGlobal+1250;
    return true;
}
bool CCustomMonster::cst_apply_health(float health){
    if(!IsGameTypeSingle()||!g_Alive()||AlreadyDie()||GetTmpPreDestroy()||H_Parent()||
       GetScriptControl()||animation_movement_controlled()||!std::isfinite(health)||health<=0||health>1)return false;
    if(auto* owner=smart_cast<CInventoryOwner*>(this))
        if(owner->IsTalking()||owner->IsTrading())return false;
    SetfHealth(std::min(health,GetMaxHealth()));
    return true;
}
bool CCustomMonster::cst_apply_life_end(){
    if(!IsGameTypeSingle()||!g_Alive()||AlreadyDie()||!OnServer()||
       GetTmpPreDestroy()||H_Parent()||GetScriptControl()||animation_movement_controlled()||
       human_being()||story_id()!=ALife::_STORY_ID(-1))return false;
    cst_clear_leases();
    KillEntity(ID());
    return true;
}

bool CCustomMonster::cst_reconcile_position(const Fvector& target)'''),
])
edit(root/"ai/stalker/ai_stalker.cpp",[
    ('    if (Remote())\n    {\n    }\n    else\n    {\n        // here is monster AI call','''    if (Remote() || cst_idle_lease_active())
    {
        m_dwLastUpdateTime = Device.dwTimeGlobal;
    }
    else
    {
        // here is monster AI call'''),
])
# The main AI branch is gated; derived monster control and A-Life continue.
# Refuse NEW conversations with a host-busy NPC without mutating native
# m_bAllowTalk or interrupting already open dialogs.
edit(root/"InventoryOwner.cpp",[
    ('#include "InventoryOwner.h"','#include "InventoryOwner.h"\n#include "CustomMonster.h"'),
    ('bool CInventoryOwner::OfferTalk(CInventoryOwner* talk_partner)\n{','''bool CInventoryOwner::OfferTalk(CInventoryOwner* talk_partner)
{
    auto* cst_self=smart_cast<CCustomMonster*>(this);
    auto* cst_partner=smart_cast<CCustomMonster*>(talk_partner);
    if((cst_self&&cst_self->cst_busy_lease_active())||(cst_partner&&cst_partner->cst_busy_lease_active())){
        Msg("[CST] NPC is busy with host");
        return false;
    }'''),
])
edit(root/"cst_engine_hook.hpp",[
    ('#include "cst_native_npc.hpp"','#include "cst_native_npc.hpp"\n#include "cst_alife_expansion.hpp"\n#include "InventoryOwner.h"\n#include "movement_manager.h"'),
    ('[CST 0.15.1] frame hook active:','[CST 0.15.5] frame hook active:'),
    ('    bool native_npc=false;','''    bool native_npc=false;
    bool host_idle=false,health_sync=false,life_sync=false,busy_sync=false;
    cst_exp::Roster roster;
    cst_native::Gate expansion_gate;
    unsigned expanded_matched=0,idle_count=0,health_count=0,life_count=0,busy_count=0;
    void expansion_command(const char*){
        if(!roster.owner){Msg("[CST A-Life] No current host roster");return;}
        Msg("[CST A-Life] map=%s live=%u dead=%u ambiguous=%u busy=%u",roster.map.c_str(),roster.alive,roster.dead,roster.ambiguous,roster.busy);
        for(const auto& row:roster.squads)Msg("[CST A-Life] squad %s members=%u",row.first.c_str(),row.second);
        for(const auto& e:roster.events)Msg("[CST A-Life] %s %s",e.type.c_str(),e.key.c_str());
        Msg("[CST A-Life] matched=%u idle=%u health=%u life=%u busy=%u",expanded_matched,idle_count,health_count,life_count,busy_count);
    }
    void expansion_frame(CLevel& level,CActor& actor,const char* map){
        if(!replica.owner||replica.level!=map){roster.clear();expansion_gate.clear();return;}
        roster.update(replica.owner,replica.revision,map,replica.records);
        if(!expansion_gate.accept(replica.owner,replica.revision,map))return;
        const auto matches=cst_exp::matches(replica.records,npc_local);
        expanded_matched=(unsigned)matches.size();idle_count=health_count=life_count=busy_count=0;
        for(const auto& m:matches){
            const auto& host=replica.records.at(m.host_id);
            auto* object=level.Objects.net_Find(u16(m.local_id-1));
            auto* npc=smart_cast<CCustomMonster*>(object);
            if(!npc||smart_cast<CActor*>(object)||npc->GetTmpPreDestroy()||npc->H_Parent())continue;
            const auto local=describe(*npc,map);
            if(!cst_exp::identity(local,host))continue;
            if(busy_sync&&local.alive&&host.alive){
                const bool busy=(host.detail.flags&12)!=0;
                npc->cst_set_busy(busy);
                if(busy)++busy_count;
            }
            if(npc->Position().distance_to_sqr(actor.Position())>70.f*70.f)continue;
            if(host_idle&&cst_exp::idle_lease(local,host)&&npc->cst_host_idle())++idle_count;
            float target=0;
            if(health_sync&&cst_exp::health_target(local,host,target)&&npc->cst_apply_health(target))++health_count;
            if(life_sync&&cst_exp::life_event(local,host)&&npc->cst_apply_life_end())++life_count;
        }
        Msg("[CST A-Life] matched=%u idle=%u health=%u life=%u busy=%u squads=%u",
            expanded_matched,idle_count,health_count,life_count,busy_count,(unsigned)roster.squads.size());
    }'''),
    ('        d.health=normalized(e.conditions().GetHealth());','''        d.health=normalized(e.conditions().GetHealth());
        if(auto* monster=smart_cast<CCustomMonster*>(&e)){
            d.extended=true;
            d.squad=unsigned(e.g_Squad())&255u;d.subgroup=unsigned(e.g_Group())&255u;
            if(monster->GetScriptControl())d.flags|=1;
            if(monster->animation_movement_controlled())d.flags|=2;
            if(auto* owner=smart_cast<CInventoryOwner*>(monster)){
                if(owner->IsTalking())d.flags|=4;
                if(owner->IsTrading())d.flags|=8;
            }
            if(e.g_Alive())d.speed=normalized(std::abs(monster->movement().speed()),100.f);
        }'''),
    ('native_gate.clear();native_applied=native_matched=native_skipped=0;','native_gate.clear();native_applied=native_matched=native_skipped=0; expansion_gate.clear();roster.clear();expanded_matched=idle_count=health_count=life_count=busy_count=0;'),
    ('native_npc=false; npc_profiles={};','native_npc=false;host_idle=health_sync=life_sync=busy_sync=false; npc_profiles={};'),
    ('        native_npc=env("CST_NATIVE_NPC")=="1";','''        native_npc=env("CST_NATIVE_NPC")=="1";
        host_idle=env("CST_HOST_IDLE")=="1";health_sync=env("CST_NPC_HEALTH")=="1";
        life_sync=env("CST_NPC_LIFE")=="1";busy_sync=env("CST_NPC_BUSY")=="1";'''),
    ('            if(!poses.empty())reconcile_npcs(level,actor,map);','            expansion_frame(level,actor,map);\n            if(!poses.empty())reconcile_npcs(level,actor,map);'),
    ('            if(native_npc)npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);','''            if(native_npc)npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);
            if(roster.owner)npc_hud+=" | squads "+std::to_string(roster.squads.size());
            if(host_idle||health_sync||life_sync||busy_sync)npc_hud+=" | AI "+std::to_string(idle_count)+" HP "+std::to_string(health_count)+" life "+std::to_string(life_count)+" busy "+std::to_string(busy_count);'''),
    ('inline void story_command(const char* args) { hook.story_console(args); }','inline void story_command(const char* args) { hook.story_console(args); }\ninline void alife_command(const char* args) { hook.expansion_command(args); }'),
    ('inline void story_command(const char*) {} }','inline void story_command(const char*) {} inline void alife_command(const char*) {} }'),
])
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("\nvoid cst_alife_console(const char* args) { cst_engine::alife_command(args); }\n")
edit(root/"console_commands.cpp",[
    ('void CCC_RegisterCommands()\n{','''void cst_alife_console(const char* args);
class CCC_CST_ALife final:public IConsole_Command {
public:
    explicit CCC_CST_ALife(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;}
    void Execute(pcstr args) override {cst_alife_console(args);}
};
void CCC_RegisterCommands()
{'''),
    ('    CMD1(CCC_CST_Story, "cst_story");','    CMD1(CCC_CST_Story, "cst_story");\n    CMD1(CCC_CST_ALife, "cst_alife");'),
])
edit("src/cst_launcher.cpp",[
    ("[CST 0.15.1]","[CST 0.15.5]"),
    ("native_npc=false;","native_npc=false,host_idle=false,health_sync=false,life_sync=false,busy_sync=false;"),
    ('else if(arg==L"--native-npc") native_npc=true;','''else if(arg==L"--native-npc") native_npc=true;
            else if(arg==L"--host-idle") {native_npc=true;host_idle=true;}
            else if(arg==L"--npc-health") {native_npc=true;health_sync=true;}
            else if(arg==L"--npc-life") {native_npc=true;life_sync=true;}
            else if(arg==L"--npc-busy") {native_npc=true;busy_sync=true;}'''),
    ('        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");','''        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");
        setvar(L"CST_HOST_IDLE",host_idle&&!host?L"1":L"0");setvar(L"CST_NPC_HEALTH",health_sync&&!host?L"1":L"0");
        setvar(L"CST_NPC_LIFE",life_sync&&!host?L"1":L"0");setvar(L"CST_NPC_BUSY",busy_sync&&!host?L"1":L"0");'''),
])
edit("src/cst_gui.cpp",[
    ("CLEAR SKY TOGETHER  /  0.15.1","CLEAR SKY TOGETHER  /  0.15.5"),
    ("CST_Launcher_0151","CST_Launcher_0155"),("CSTLauncher0151","CSTLauncher0155"),
    ("DOORS, NATIVE_NPC, PLAY","DOORS, NATIVE_NPC, IDLE, HEALTH, LIFE, BUSY, PLAY"),
    ("doors,native_npc,play,stop_button,status;","doors,native_npc,idle,health,life,busy,play,stop_button,status;"),
    ('    if(local&&checked(native_npc))s+=L" --native-npc";','''    if(local&&checked(native_npc))s+=L" --native-npc";
    if(local&&checked(idle))s+=L" --host-idle";
    if(local&&checked(health))s+=L" --npc-health";
    if(local&&checked(life))s+=L" --npc-life";
    if(local&&checked(busy))s+=L" --npc-busy";'''),
    ("for(HWND w:{world,npc,inv,interact,doors,native_npc})","for(HWND w:{world,npc,inv,interact,doors,native_npc,idle,health,life,busy})"),
    ("15,185,522,257","15,185,522,385"),
    ("        set(visual,true);set(world,true);set(interact,true);",'''        idle=control(L"BUTTON",L"Host idle authority (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,432,485,26,IDLE);
        health=control(L"BUTTON",L"NPC health sync (non-story, experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,464,485,26,HEALTH);
        life=control(L"BUTTON",L"Mutant life-state sync (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,496,485,26,LIFE);
        busy=control(L"BUTTON",L"Host NPC conversation reservation",BS_AUTOCHECKBOX|WS_TABSTOP,30,528,485,26,BUSY);
        set(visual,true);set(world,true);set(interact,true);'''),
    ("22,457,247,40,PLAY","22,585,247,40,PLAY"),
    ("280,457,249,40,STOP","280,585,249,40,STOP"),
    ("22,509,507,30,FOLDER","22,637,507,30,FOLDER"),
    ("22,553,507,60,STATUS","22,681,507,60,STATUS"),
    ("570,662,nullptr","570,790,nullptr"),
])
for path in ("tests/session_test.py","tests/living_wire_test.py","tests/inventory_test.py","tests/interactions_test.py","tests/story_test.py"):
    edit(path,[("Clear Sky Together 0.15.1","Clear Sky Together 0.15.5")])
shutil.copyfile("ci/expansion_test.cpp","tests/expansion_test.cpp")
runtime=Path("ci-runtime")
readme=runtime/"CST_0.15.1_README.txt"
s=readme.read_text(encoding="utf-8").replace("0.15.1 - Unified A-Life (native position experiment)","0.15.5 - Unified A-Life Expansion")
s+="""

New isolated local test options, OFF by default:
- Host idle authority: for uniquely matched, ordinary, alive, stationary
  NPCs with no script/animation/dialog control, temporarily bypass the main
  guest AI decision branch. Derived monster controls and local movement
  still run. Leases expire in 1.25 game-device seconds without refresh.
- NPC health sync: real positive health for matched ordinary living NPCs.
  No resurrection or damage attribution; local condition simulation remains.
- Mutant life-state sync: matching non-story dead host mutants can trigger
  the native guest death event once. No forced death of stalkers or story
  NPCs. Existing script and death callbacks may still run.
- Host NPC conversation reservation: refuse new offers of talk involving
  an NPC marked busy by host. Existing dialogs and trade transactions are
  not copied or forcibly closed.
The new options imply native NPC mode. For ordinary play leave them off
until tested. Native matching never uses runtime IDs across saves.
cst_alife prints host team/squad/group membership and last 24 observed
lifecycle/group/interaction changes. Online/not observed are snapshot
observations, not proof of spawning/deletion: the snapshot is capped.
No creation/removal of arbitrary native NPCs, offline simulation or
shared combat yet. Same-save, same-map local test only; back up profiles.
"""
(runtime/"CST_0.15.5_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.15.5 A-Life expansion overlay applied")
