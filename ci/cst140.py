"""CST 0.14.0: unified launcher and host interaction snapshots."""
from pathlib import Path
import shutil

def edit(path, replacements):
    p=Path(path)
    s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: expected one anchor, found {s.count(old)}: {old[:100]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

root=Path("upstream/src/xrGame")
for folder in (Path("src"),root):
    shutil.copyfile("ci/cst_interactions.hpp",folder/"cst_interactions.hpp")
shutil.copyfile("ci/cst_gui.cpp","src/cst_gui.cpp")
edit("CMakeLists.txt",[("VERSION 0.13.0","VERSION 0.14.0")])
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nif(WIN32)\n  add_executable(cst_gui WIN32 src/cst_gui.cpp)\n  target_link_libraries(cst_gui PRIVATE user32 gdi32 shell32)\n  add_test(NAME launcher_gui_selftest COMMAND cst_gui --self-test)\nendif()\n")

edit("src/server.cpp",[
    ('#include "cst_inventory.hpp"','#include "cst_inventory.hpp"\n#include "cst_interactions.hpp"'),
    ('    cst_inv::Ledger inventory;','    cst_inv::Ledger inventory;\n    cst_inter::Store interactions;'),
    ('world.inventory.clear_ground();','world.inventory.clear_ground();world.interactions.clear();') if False else
    ('if(id==world.host&&!p.level.empty()){world.alife.host_changed();world.inventory.clear_ground();}',
     'if(id==world.host&&!p.level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();}'),
    ('if(id==world.host&&!world.players.at(id).level.empty()){world.alife.host_changed();world.inventory.clear_ground();}',
     'if(id==world.host&&!world.players.at(id).level.empty()){world.alife.host_changed();world.inventory.clear_ground();world.interactions.clear();}'),
    ('    if(op=="INVREAD" && end(in))','''    if(op=="INTERREAD" && end(in)) return world.interactions.view(world.host,world.players.at(id).level);
    if(op=="INTERSCAN") return world.interactions.submit(id,world.host,world.players.at(id).level,in);
    if(op=="INVREAD" && end(in))'''),
    ('world.alife.host_changed(); world.coop.host_changed();','world.alife.host_changed(); world.coop.host_changed(); world.interactions.clear();'),
    ('Clear Sky Together 0.13.0 |','Clear Sky Together 0.14.0 |'),
])
edit("src/bridge.h",[
    ('CST_API void cst_stop();','''CST_API int cst_interact_enable();
CST_API int cst_interact_submit(const char* scan);
CST_API int cst_interact_read(char* output,unsigned capacity);
CST_API void cst_stop();'''),
])
edit("src/bridge.cpp",[
    ('#include "cst_session.hpp"','#include "cst_session.hpp"\n#include "cst_interactions.hpp"'),
    ('void reset_inv() {','''std::string inter_pending,inter_snapshot;
bool inter_enabled=false;
uint64_t inter_generation=0;
Clock::time_point inter_received{};
void reset_inter(){inter_pending.clear();inter_snapshot.clear();inter_enabled=false;inter_received={};++inter_generation;}
void reset_inv() {
    reset_inter();'''),
    ('if(current_host!=host) { coop_snapshot.clear();','if(current_host!=host) { inter_snapshot.clear();inter_pending.clear();++inter_generation; coop_snapshot.clear();'),
    ('auto next_coop=Clock::now();','auto next_coop=Clock::now(); auto next_inter=Clock::now();'),
    ('            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});','''            if(Clock::now()>=next_inter){
                next_inter=Clock::now()+milliseconds(500);
                std::string scan;bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);enabled=inter_enabled;generation=inter_generation;scan.swap(inter_pending);}
                if(enabled){
                    if(!scan.empty()&&self==host&&!exchange(s.fd,scan,reply)){report("ERROR interactions upload");return;}
                    if(!exchange(s.fd,"INTERREAD",reply)){report("ERROR interactions read");return;}
                    cst_inter::Snapshot snapshot;const bool valid=cst_inter::parse(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(inter_enabled&&generation==inter_generation){
                        if(valid&&(!snapshot.host||snapshot.host==current_host)){inter_snapshot=reply;inter_received=Clock::now();}
                        else {inter_snapshot.clear();inter_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});'''),
])
with Path("src/bridge.cpp").open("a",encoding="utf-8") as f:
    f.write("""
int cst_interact_enable(){
    try{std::lock_guard<std::mutex> l(data);if(stop||!current_self)return 0;inter_enabled=true;return 1;}catch(...){return 0;}
}
int cst_interact_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input);
        if(s.size()>16384||s.rfind("INTERSCAN ",0)!=0||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host)return 0;
        inter_enabled=true;inter_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_interact_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(inter_snapshot.empty()||Clock::now()-inter_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(inter_snapshot,output,capacity);
    }catch(...){return -1;}
}
""")

# Read actual paused blend state without probing non-animated physics models.
edit(root/"PhysicObject.h",[
    ("    float anim_time_get();","    float anim_time_get();\n    bool cst_door_pose(float& phase,float& duration,bool& playing) const;"),
])
edit(root/"PhysicObject.cpp",[
    ("float CPhysicObject::anim_time_get()","""bool CPhysicObject::cst_door_pose(float& phase,float& duration,bool& playing) const
{
    if(!m_anim_blend)return false;
    phase=m_anim_blend->timeCurrent;duration=m_anim_blend->timeTotal;playing=m_anim_blend->playing;
    return duration>0.f && phase>=0.f && phase<=duration;
}

float CPhysicObject::anim_time_get()"""),
])
edit(root/"cst_engine_hook.hpp",[
    ('#include "cst_session.hpp"','''#include "cst_session.hpp"
#include "cst_interactions.hpp"
#include "PhysicObject.h"
#include "CustomZone.h"
#include "InventoryBox.h"'''),
    ('[CST 0.13.0] frame hook active:','[CST 0.14.0] frame hook active:'),
    ('    std::string hud_text;','''    std::string hud_text;
    using InterEnable=int(*)();
    InterEnable inter_enable=nullptr;
    WorldSubmit inter_submit=nullptr;
    Status inter_read=nullptr;
    bool interactions_enabled=false,doors_enabled=false;
    std::chrono::steady_clock::time_point next_interaction{};
    cst_inter::Snapshot inter_view;
    std::string inter_hud;
    uint64_t last_inter_revision=0;
    void reset_interactions(){inter_view={};inter_hud.clear();last_inter_revision=0;next_interaction={};}
    void interaction_command(const char*){
        if(!interactions_enabled||!inter_view.host){Msg("[CST interactions] No current host snapshot. Enable interaction telemetry and load same map.");return;}
        Msg("[CST interactions] map=%s objects=%u",inter_view.map.c_str(),(unsigned)inter_view.objects.size());
        for(const auto& row:inter_view.objects)
            Msg("[CST interactions] %s %s state=%u count=%u phase=%.2f/%.2f",row.kind.c_str(),row.name.c_str(),row.state,row.count,row.phase,row.duration);
    }
    bool describe_interaction(IGameObject* object,cst_inter::Object& row){
        auto* game=smart_cast<CGameObject*>(object);
        if(!game||game->H_Parent()||game->GetTmpPreDestroy()||game->ID()==u16(-1))return false;
        auto section=game->cNameSect(),name=game->cName();
        if(!section.c_str()||!name.c_str()||!cst_inter::token(section.c_str())||!cst_inter::token(name.c_str()))return false;
        row.id=unsigned(game->ID())+1;row.section=section.c_str();row.name=name.c_str();
        auto story=game->story_id();if(story!=ALife::_STORY_ID(-1))row.story=uint64_t(story)+1;
        const auto& p=game->Position();row.x=p.x;row.y=p.y;row.z=p.z;
        if(auto* box=smart_cast<CInventoryBox*>(object)){
            row.kind="box";row.state=(box->closed()?1u:0u)|(box->can_take()?2u:0u)|(box->in_use()?4u:0u);row.count=(unsigned)box->m_items.size();
        }else if(auto* zone=smart_cast<CCustomZone*>(object)){
            row.kind="zone";row.state=(unsigned)zone->ZoneState();
        }else if(auto* physics=smart_cast<CPhysicObject*>(object)){
            auto visual=game->cNameVisual();std::string key=row.name+" "+row.section+" "+(visual.c_str()?visual.c_str():"");
            for(char& c:key)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
            if(key.find("door")==std::string::npos)return false;
            bool playing=false;
            if(!physics->cst_door_pose(row.phase,row.duration,playing))return false;
            row.kind="door";row.state=playing?1u:0u;
        }else return false;
        return cst_inter::valid(row);
    }
    void interactions_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
        if(!interactions_enabled||!inter_enable||!inter_submit||!inter_read||!world_role||now<next_interaction)return;
        next_interaction=now+std::chrono::milliseconds(750);
        const int role=world_role();
        if(!role||!inter_enable()){reset_interactions();next_interaction=now+std::chrono::milliseconds(750);return;}
        struct Entry{cst_inter::Object row;IGameObject* object;float distance;};
        std::vector<Entry> local;
        for(u32 i=0;i<level.Objects.o_count();++i){
            auto* object=level.Objects.o_get_by_iterator(i);
            if(!object)continue;
            const auto distance=object->Position().distance_to_sqr(actor.Position());
            if(!std::isfinite(distance)||distance>90.f*90.f)continue;
            cst_inter::Object row;
            if(describe_interaction(object,row))local.push_back({std::move(row),object,distance});
        }
        if(role==2){
            std::sort(local.begin(),local.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
            if(local.size()>cst_inter::limit)local.resize(cst_inter::limit);
            std::vector<cst_inter::Object> rows;for(auto& x:local)rows.push_back(x.row);
            const auto scan=cst_inter::scan(map,rows);if(!scan.empty())inter_submit(scan.c_str());
        }
        char buffer[16384]{};
        cst_inter::Snapshot snapshot;
        if(inter_read(buffer,sizeof(buffer))<=0||!cst_inter::parse(buffer,snapshot)||!snapshot.host||snapshot.map!=map){
            inter_view={};inter_hud=" | objects: waiting";return;
        }
        unsigned matched=0,different=0,applied=0;
        if(role==1)for(const auto& host:snapshot.objects){
            Entry* candidate=nullptr;unsigned n=0,remote_n=0;
            for(auto& x:local)if(cst_inter::same_identity(x.row,host)){candidate=&x;++n;}
            for(const auto& other:snapshot.objects)if(cst_inter::same_identity(other,host))++remote_n;
            if(n!=1||remote_n!=1)continue;
            ++matched;const auto& here=candidate->row;
            if(here.state!=host.state||here.count!=host.count||std::abs(here.phase-host.phase)>.05f)++different;
            if(doors_enabled&&cst_inter::may_apply(here,host)){
                if(auto* door=smart_cast<CPhysicObject*>(candidate->object)){
                    door->anim_time_set(host.phase);++applied;
                }
            }
        }
        inter_hud=" | objects: "+std::to_string(snapshot.objects.size());
        if(role==1)inter_hud+=" / "+std::to_string(matched)+" matched";
        if(last_inter_revision!=snapshot.revision){
            last_inter_revision=snapshot.revision;
            Msg("[CST interactions] objects=%u matched=%u different=%u door_pose_applied=%u",(unsigned)snapshot.objects.size(),matched,different,applied);
        }
        inter_view=std::move(snapshot);
    }'''),
    ('inv_enabled=false; next_inv_scan={};','inv_enabled=false; next_inv_scan={}; inter_enable=nullptr;inter_submit=nullptr;inter_read=nullptr;interactions_enabled=false;doors_enabled=false;reset_interactions();'),
    ('        Msg("[CST] network bridge started");','''        inter_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_interact_enable"));
        inter_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_interact_submit"));
        inter_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_interact_read"));
        interactions_enabled=env("CST_INTERACTIONS")=="1";doors_enabled=interactions_enabled&&env("CST_DOOR_SYNC")=="1";
        Msg("[CST] interactions=%d door_pose=%d",interactions_enabled?1:0,doors_enabled?1:0);
        Msg("[CST] network bridge started");'''),
    ('if(gate!=0) {hud_text.clear();reset_session();}','if(gate!=0) {hud_text.clear();reset_session();reset_interactions();}'),
    ('        inventory_frame(level,*actor,map.c_str(),now);','        inventory_frame(level,*actor,map.c_str(),now);\n        interactions_frame(level,*actor,map.c_str(),now);'),
    ('hud_text+=coop_hud+npc_hud;','hud_text+=coop_hud+npc_hud+inter_hud;'),
    ('inline void inventory_command(const char* args) { hook.inventory_command(args); }','inline void inventory_command(const char* args) { hook.inventory_command(args); }\ninline void interaction_command(const char* args) { hook.interaction_command(args); }'),
    ('inline void inventory_command(const char*) {} }','inline void inventory_command(const char*) {} inline void interaction_command(const char*) {} }'),
])
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("\nvoid cst_interactions_console(const char* args) { cst_engine::interaction_command(args); }\n")
edit(root/"console_commands.cpp",[
    ('void CCC_RegisterCommands()\n{','''void cst_interactions_console(const char* args);
class CCC_CST_Interactions final:public IConsole_Command {
public:
    explicit CCC_CST_Interactions(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;}
    void Execute(pcstr args) override {cst_interactions_console(args);}
};
void CCC_RegisterCommands()
{'''),
    ('    CMD1(CCC_CST_Inventory, "cst_inventory");','    CMD1(CCC_CST_Inventory, "cst_inventory");\n    CMD1(CCC_CST_Interactions, "cst_interactions");'),
])

edit("src/cst_launcher.cpp",[
    ("[CST 0.13.0]","[CST 0.14.0]"),
    ('std::wstring role=argv[1], ip=L"127.0.0.1";','''const bool single=argc==2&&std::wstring(argv[1])==L"--single";
        std::wstring role=single?L"guest":argv[1], ip=L"127.0.0.1", player;'''),
    ('inventory_lab=false;','inventory_lab=false, interactions=false, doors=false, no_world=false;'),
    ('else if(arg==L"--inventory") {world=true;inventory_lab=true;}','''else if(arg==L"--inventory") {world=true;inventory_lab=true;}
            else if(arg==L"--name"&&i+1<argc) player=argv[++i];
            else if(arg==L"--interactions") interactions=true;
            else if(arg==L"--doors") {interactions=true;doors=true;}
            else if(arg==L"--no-world") no_world=true;'''),
    ('        if(local && ip!=L"127.0.0.1")','''        if(player.empty())player=host?L"Host":L"Guest";
        if(player.size()>48||player.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::wstring::npos)
            throw std::runtime_error("Invalid player name");
        if(no_world)world=false;
        if(interactions&&!local)throw std::runtime_error("Interaction lab requires isolated local profiles");
        if(local && ip!=L"127.0.0.1")'''),
    ('setvar(L"CST_NAME",host?L"Host":L"Guest");','setvar(L"CST_NAME",player.c_str());'),
    ('        setvar(L"CST_IP",ip.c_str());','''        if(!single){
        setvar(L"CST_INTERACTIONS",interactions?L"1":L"0");setvar(L"CST_DOOR_SYNC",doors?L"1":L"0");
        setvar(L"CST_IP",ip.c_str());'''),
    ("        std::wstring command=L\"\\\"\"+exe.wstring()+L\"\\\"\"+args;", '''        }else{
            // The original data profile is locked; remove inherited CST variables before game start.
            auto* block=GetEnvironmentStringsW();
            if(!block)throw std::runtime_error("Cannot read environment");
            std::vector<std::wstring> keys;
            for(auto* p=block;*p;p+=wcslen(p)+1){std::wstring v(p);auto eq=v.find(L'=');
                if(eq!=std::wstring::npos&&v.size()>4&&_wcsnicmp(v.c_str(),L"CST_",4)==0)keys.push_back(v.substr(0,eq));}
            FreeEnvironmentStringsW(block);
            for(const auto& key:keys)SetEnvironmentVariableW(key.c_str(),nullptr);
        }
''' + "        std::wstring command=L\"\\\"\"+exe.wstring()+L\"\\\"\"+args;"),
])
for path in ("tests/session_test.py","tests/living_wire_test.py","tests/inventory_test.py"):
    edit(path,[("Clear Sky Together 0.13.0","Clear Sky Together 0.14.0")])
shutil.copyfile("ci/interactions_test.py","tests/interactions_test.py")

runtime=Path("ci-runtime")
# Keep the old scripts in a support subdirectory only, rather than installing
# another series of root .cmd files. Old files from previous installations
# are not deleted automatically.
support=runtime/"CST_Legacy"
support.mkdir(exist_ok=True)
for path in runtime.glob("CST_*.cmd"):
    path.unlink()
# No stale scripts in support: %~dp0 in the old scripts assumes game root.
support.rmdir()
readme=runtime/"CST_0.13.0_README.txt"
readme.unlink()
(runtime/"CST_0.14.0_README.txt").write_text("""Clear Sky Together 0.14.0 - Unified Launcher / Interaction Sync

Install bin and CST_LAUNCHER.exe into the existing OpenXRay Clear Sky game.
Keep original archives, gamedata, fsgame.ltx and cst_profiles. No root CMD
launchers are shipped in 0.14.0. Previously installed CMD files are obsolete;
you may keep or manually remove only the old CST_*.cmd files.
Run CST_LAUNCHER.exe. Local two-player test is selected by default.
PLAY launches a loopback server and two isolated clients. Load the same map.
Host / Join / Server only accept IPv4 and Latin player names; host and guest
use the original game profile, local test uses separate existing profiles.
No public server exposure: the experimental network has no authentication.
If Windows reports error 740, check the game executable compatibility settings;
use authorized administrator launch only if needed. No automatic elevation.
Close both games before stopping the owned server. Closing the GUI does not
terminate the games or server; close the separate server console when done.

Optional local settings: model preview, clock/weather, NPC preview, inventory
lab, interaction telemetry, paused door pose. NPC and inventory labs are off
by default. Inventory remains a virtual test ledger. cst_inventory help/list.
cst_interactions prints host door, anomaly and container states on the same
map. Up to 64 objects within 90m of host; snapshots expire after 4 seconds.
Door pose option is OFF by default: only unambiguous matching paused animated
doors with matching duration can receive a new animation phase. No script
callbacks, unlocking, physics authority, zone damage, contents or quest logic
is replicated. Compare both clients before enabling on backed-up local saves.
No native item transfers or full shared AI yet. Manual Windows GUI and
in-game tests remain necessary after CI passes.
""",encoding="utf-8")
print("CST 0.14.0 unified GUI and interactions overlay applied")
