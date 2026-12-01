"""CST 0.16.0 - cross-map A-Life census and offline movement experiment."""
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
    shutil.copyfile("ci/cst_zone_census.hpp",folder/"cst_zone_census.hpp")
for name in ("cst_zone_mailbox.hpp","cst_zone_engine.hpp"):
    shutil.copyfile("ci/"+name,root/name)
# Pass the protected registry explicitly from CALifeUpdateManager::update().
# The helper must not access the virtual base's protected objects() itself.
edit(root/"cst_zone_engine.hpp",[
    ('void cst_zone_update(CALifeUpdateManager& manager)', 'void cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry)'),
    ('manager.objects().objects()', 'registry.objects()'),
    ('manager.objects().object(creature->m_group_id,true)', 'registry.object(creature->m_group_id,true)'),
    ('manager.objects().object(creature->m_smart_terrain_id,true)', 'registry.object(creature->m_smart_terrain_id,true)'),
])
edit("CMakeLists.txt",[("VERSION 0.15.5","VERSION 0.16.0")])
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_zone_test tests/zone_test.cpp)\nadd_test(NAME zone_census COMMAND cst_zone_test)\n")
edit("src/server.cpp",[
    ('#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_zone_census.hpp"'),
    ('    cst_story::Store story;','    cst_story::Store story;\n    cst_zone::Store zone;'),
    ('world.interactions.clear();}', 'world.interactions.clear();world.zone.clear();') if False else
    ('if(id==world.host&&!p.level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();}', 'if(id==world.host&&!p.level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();world.zone.clear();}'),
    ('if(id==world.host&&!world.players.at(id).level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();}', 'if(id==world.host&&!world.players.at(id).level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();world.zone.clear();}'),
    ('world.story.host_changed();','world.story.host_changed();world.zone.clear();'),
    ('    if(op=="STORYREAD" && end(in))','''    if(op=="ZONEREAD" && end(in)) return world.zone.view(world.host);
    if(op=="ZONEPUT") return world.zone.submit(id,world.host,world.players.at(id).level,in);
    if(op=="STORYREAD" && end(in))'''),
    ('Clear Sky Together 0.15.5 |','Clear Sky Together 0.16.0 |'),
])
edit("src/bridge.h",[
    ('CST_API void cst_stop();','''CST_API int cst_zone_enable();
CST_API int cst_zone_submit(const char* scan);
CST_API int cst_zone_read(char* output,unsigned capacity);
CST_API void cst_stop();'''),
])
edit("src/bridge.cpp",[
    ('#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_zone_census.hpp"'),
    ('void reset_story(){','''std::string zone_pending,zone_snapshot;
bool zone_enabled=false;
uint64_t zone_generation=0;
Clock::time_point zone_received{};
void reset_zone(){zone_pending.clear();zone_snapshot.clear();zone_enabled=false;zone_received={};++zone_generation;}
void reset_story(){reset_zone();'''),
    ('auto next_story=Clock::now();','auto next_story=Clock::now(); auto next_zone=Clock::now();'),
    ('            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});','''            if(Clock::now()>=next_zone){
                next_zone=Clock::now()+milliseconds(1000);
                std::string scan;bool enabled=false;uint64_t gen=0;
                {std::lock_guard<std::mutex> l(data);enabled=zone_enabled;gen=zone_generation;scan.swap(zone_pending);}
                if(enabled){
                    if(!scan.empty()&&self==host&&!exchange(s.fd,scan,reply)){report("ERROR zone upload");return;}
                    if(!exchange(s.fd,"ZONEREAD",reply)){report("ERROR zone read");return;}
                    cst_zone::Snapshot snap;const bool valid=cst_zone::parse(reply,snap);
                    std::lock_guard<std::mutex> l(data);
                    if(zone_enabled&&gen==zone_generation){
                        if(valid&&(!snap.owner||snap.owner==current_host)){zone_snapshot=reply;zone_received=Clock::now();}
                        else {zone_snapshot.clear();zone_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});'''),
])
with Path("src/bridge.cpp").open("a",encoding="utf-8") as f:
    f.write("""
int cst_zone_enable(){
    try{std::lock_guard<std::mutex> l(data);if(stop||!current_self)return 0;zone_enabled=true;return 1;}catch(...){return 0;}
}
int cst_zone_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;cst_zone::Census census;
        if(s.size()>=cst_zone::capacity-128||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op)||op!="ZONEPUT"||!cst_zone::read(in,census))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host)return 0;
        zone_enabled=true;zone_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_zone_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(zone_snapshot.empty()||Clock::now()-zone_received>seconds(5)){output[0]=0;return 0;}
        return copy_world(zone_snapshot,output,capacity);
    }catch(...){return -1;}
}
""")
edit(root/"alife_update_manager.cpp",[
    ('using namespace ALife;','''#include "cst_zone_engine.hpp"
using namespace ALife;'''),
    ('    update_scheduled(false);\n}','    update_scheduled(false);\n    if(!m_changing_level)cst_zone_update(*this,objects());\n}'),
])
edit(root/"cst_engine_hook.hpp",[
    ('#include "cst_alife_expansion.hpp"','#include "cst_alife_expansion.hpp"\n#include "cst_zone_mailbox.hpp"'),
    ('[CST 0.15.5] frame hook active:','[CST 0.16.0] frame hook active:'),
    ('    std::string hud_text;','''    std::string hud_text;
    using ZoneEnable=int(*)();
    ZoneEnable zone_enable=nullptr;
    WorldSubmit zone_submit=nullptr;
    Status zone_read=nullptr;
    bool zone_reconcile=false;
    cst_zone::Snapshot zone_view;
    std::string zone_hud;
    std::chrono::steady_clock::time_point next_zone{};
    unsigned zone_corrected=0;
    void reset_zone_view(){cst_zone::mailbox.reset();zone_view={};zone_hud.clear();next_zone={};zone_corrected=0;}
    void zone_console(const char* args){
        if(!zone_view.owner){Msg("[CST Zone] Waiting for host ALife census");return;}
        const auto& c=zone_view.census;
        const std::string cmd=args?args:"";
        if(cmd=="help"){Msg("[CST Zone] cst_zone list | squads | sites | entities | help");return;}
        Msg("[CST Zone] host=%u total=%u details=%u complete=%u areas_complete=%u corrected=%u",
            zone_view.owner,c.total,(unsigned)c.rows.size(),c.complete?1u:0u,c.areas_complete?1u:0u,zone_corrected);
        if(cmd=="squads"||cmd=="entities"){
            for(const auto& r:c.rows){
                if(cmd=="squads"&&r.kind!="squad")continue;
                Msg("[CST Zone] %s %s map=%s team=%u squad=%s site=%s online=%u alive=%u members=%u",
                    r.kind.c_str(),r.name.c_str(),r.level.c_str(),r.team,r.squad.c_str(),r.site.c_str(),r.online,r.alive,r.members);
            }
        }else if(cmd=="sites"){
            std::map<std::string,std::map<unsigned,unsigned>> sites;
            for(const auto& r:c.rows)if(r.kind!="squad"&&r.alive&&r.site!="-"&&r.site!="unknown")++sites[r.level+"/"+r.site][r.team];
            for(const auto& row:sites)for(const auto& team:row.second)Msg("[CST Zone] site=%s team=%u observed=%u",row.first.c_str(),team.first,team.second);
            Msg("[CST Zone] Site assignment sample, not faction ownership");
        }else{
            for(const auto& a:c.areas)Msg("[CST Zone] %s team=%u live=%u online=%u offline=%u dead=%u squads=%u",
                a.level.c_str(),a.team,a.live,a.online,a.live-a.online,a.dead,a.groups);
        }
    }
    void zone_frame(const char* map,std::chrono::steady_clock::time_point now){
        if(!zone_enable||!zone_read||!zone_submit||!world_role||now<next_zone)return;
        next_zone=now+std::chrono::milliseconds(750);
        const int role=world_role();
        if(!role||!zone_enable()){reset_zone_view();next_zone=now+std::chrono::milliseconds(750);return;}
        char buf[cst_zone::capacity]{};
        cst_zone::Snapshot snapshot;
        if(zone_read(buf,sizeof(buf))<=0||!cst_zone::parse(buf,snapshot))snapshot={};
        const auto pending=cst_zone::mailbox.get();
        zone_corrected=pending.second;
        if(role==2&&!pending.first.empty())zone_submit(pending.first.c_str());
        cst_zone::mailbox.configure(role,map,role==1&&zone_reconcile,snapshot);
        if(!snapshot.owner){zone_view={};zone_hud=" | Zone: waiting";return;}
        unsigned live=0,online=0,squads=0;
        for(const auto& a:snapshot.census.areas){live+=a.live;online+=a.online;squads+=a.groups;}
        zone_hud=" | Zone "+std::to_string(live-online)+" offline / "+std::to_string(squads)+" squads";
        if(!snapshot.census.areas_complete)zone_hud+=" partial";
        if(zone_reconcile)zone_hud+=" corrected "+std::to_string(zone_corrected);
        zone_view=std::move(snapshot);
    }'''),
    ('story_status=nullptr;reset_story_view();','story_status=nullptr;reset_story_view();zone_enable=nullptr;zone_submit=nullptr;zone_read=nullptr;zone_reconcile=false;reset_zone_view();'),
    ('        Msg("[CST] network bridge started");','''        zone_enable=reinterpret_cast<ZoneEnable>(GetProcAddress(module,"cst_zone_enable"));
        zone_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_zone_submit"));
        zone_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_zone_read"));
        zone_reconcile=env("CST_ZONE_RECONCILE")=="1";
        Msg("[CST] cross-level zone transport=%d",zone_enable&&zone_submit&&zone_read?1:0);
        Msg("[CST] network bridge started");'''),
    ('if(gate!=0) {hud_text.clear();reset_session();reset_interactions();reset_story_view();}','if(gate!=0) {hud_text.clear();reset_session();reset_interactions();reset_story_view();reset_zone_view();}'),
    ('        story_frame(level,map.c_str(),now);','        story_frame(level,map.c_str(),now);\n        zone_frame(map.c_str(),now);'),
    ('hud_text+=coop_hud+npc_hud+inter_hud+story_hud;','hud_text+=coop_hud+npc_hud+inter_hud+story_hud+zone_hud;'),
    ('inline void alife_command(const char* args) { hook.expansion_command(args); }','inline void alife_command(const char* args) { hook.expansion_command(args); }\ninline void zone_command(const char* args) { hook.zone_console(args); }'),
    ('inline void alife_command(const char*) {} }','inline void alife_command(const char*) {} inline void zone_command(const char*) {} }'),
])
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("\nvoid cst_zone_console(const char* args) { cst_engine::zone_command(args); }\n")
edit(root/"console_commands.cpp",[
    ('void CCC_RegisterCommands()\n{','''void cst_zone_console(const char* args);
class CCC_CST_Zone final:public IConsole_Command {
public:
    explicit CCC_CST_Zone(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;}
    void Execute(pcstr args) override {cst_zone_console(args);}
};
void CCC_RegisterCommands()
{'''),
    ('    CMD1(CCC_CST_ALife, "cst_alife");','    CMD1(CCC_CST_ALife, "cst_alife");\n    CMD1(CCC_CST_Zone, "cst_zone");'),
])
edit("src/cst_launcher.cpp",[
    ("[CST 0.15.5]","[CST 0.16.0]"),
    ("life_sync=false,busy_sync=false;","life_sync=false,busy_sync=false,zone_reconcile=false;"),
    ('else if(arg==L"--npc-busy") {native_npc=true;busy_sync=true;}','else if(arg==L"--npc-busy") {native_npc=true;busy_sync=true;}\n            else if(arg==L"--zone-reconcile") zone_reconcile=true;'),
    ('if(native_npc&&!local)throw','if(zone_reconcile&&!local)throw std::runtime_error("Offline reconciliation requires isolated local profiles");\n        if(native_npc&&!local)throw'),
    ('        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");','        setvar(L"CST_ZONE_RECONCILE",zone_reconcile&&!host?L"1":L"0");\n        setvar(L"CST_NATIVE_NPC",native_npc&&!host?L"1":L"0");'),
])
edit("src/cst_gui.cpp",[
    ("CLEAR SKY TOGETHER  /  0.15.5","CLEAR SKY TOGETHER  /  0.16.0"),
    ("CST_Launcher_0155","CST_Launcher_0160"),("CSTLauncher0155","CSTLauncher0160"),
    ("HEALTH, LIFE, BUSY, PLAY","HEALTH, LIFE, BUSY, ZONE, PLAY"),
    ("idle,health,life,busy,play,stop_button,status;","idle,health,life,busy,zone,play,stop_button,status;"),
    ('    if(local&&checked(busy))s+=L" --npc-busy";','    if(local&&checked(busy))s+=L" --npc-busy";\n    if(local&&checked(zone))s+=L" --zone-reconcile";'),
    ("native_npc,idle,health,life,busy})","native_npc,idle,health,life,busy,zone})"),
    ("15,185,522,385","15,185,522,417"),
    ("        set(visual,true);set(world,true);set(interact,true);",'''        zone=control(L"BUTTON",L"Offline A-Life graph movement (experimental)",BS_AUTOCHECKBOX|WS_TABSTOP,30,560,485,26,ZONE);
        set(visual,true);set(world,true);set(interact,true);'''),
    ("22,585,247,40,PLAY","22,617,247,40,PLAY"),
    ("280,585,249,40,STOP","280,617,249,40,STOP"),
    ("22,637,507,30,FOLDER","22,669,507,30,FOLDER"),
    ("22,681,507,60,STATUS","22,713,507,60,STATUS"),
    ("570,790,nullptr","570,822,nullptr"),
])
for path in ("tests/session_test.py","tests/living_wire_test.py","tests/inventory_test.py","tests/interactions_test.py","tests/story_test.py"):
    edit(path,[("Clear Sky Together 0.15.5","Clear Sky Together 0.16.0")])
for name in ("zone_test.cpp","zone_wire_test.py"):
    shutil.copyfile("ci/"+name,"tests/"+name)
runtime=Path("ci-runtime")
readme=runtime/"CST_0.15.5_README.txt"
s=readme.read_text(encoding="utf-8").replace("0.15.5 - Unified A-Life Expansion","0.16.0 - Full A-Life foundation")
s+="""

Cross-level A-Life registry: all registered monsters/stalkers and native
online/offline squads counted by level/team; up to 128 detail records and
128 aggregate rows per snapshot, truncation flagged. Native group membership,
smart-terrain assignment, graph positions, online/offline and alive state
are collected on the actual ALife update thread. Only validated value data
crosses the thread boundary. The host owns the network census; snapshots
expire after 5 seconds and on host change or level unload.
Use cst_zone list / squads / sites / entities / help. The sites list is
observed assignments from the bounded sample, not authoritative ownership.
Census is automatic for multiplayer. Offline A-Life graph movement is a
separate experimental checkbox, off by default, local tests only.
It attempts adjacent graph-vertex correction for uniquely matched, existing,
alive standalone non-story offline mutants with no squad, smart terrain or
children. Both graphs must have identical GUID and vertex count; destination
must appear in two fresh host snapshots, both endpoints outside both players'
loaded maps. Up to four corrections per scheduler sample, through the native
teleport_object API. No arbitrary coordinate, spawning or deletion. Other
native AI and faction war scripts remain independent; real shared control
points, faction simulation, cross-map players and complete spawning are not
implemented. Back up profiles before enabling and keep 0.15.5 as rollback.
"""
(runtime/"CST_0.16.0_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.16.0 cross-level ALife overlay applied")
