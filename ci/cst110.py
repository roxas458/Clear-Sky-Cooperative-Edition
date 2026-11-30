"""CST 0.11.0: host environment, player status, inventory and task snapshots."""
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

shutil.copyfile("ci/cst_session.hpp","src/cst_session.hpp")
shutil.copyfile("ci/cst_session.hpp","upstream/src/xrGame/cst_session.hpp")
edit("CMakeLists.txt",[("VERSION 0.10.4","VERSION 0.11.0")])
edit("src/server.cpp",[
    ('#include "world_state.hpp"','#include "world_state.hpp"\n#include "cst_session.hpp"'),
    ('    cst::WorldState alife;','    cst::WorldState alife;\n    cst_sync::Session coop;'),
    ('p.level=level; p.x=x;', 'if(p.level!=level) world.coop.remove(id); p.level=level; p.x=x;'),
    ('if(op=="HIDE" && end(in)) { world.players.at(id).level.clear();','if(op=="HIDE" && end(in)) { world.coop.remove(id); world.players.at(id).level.clear();'),
    ('    if(op=="DIAG" && end(in)) {','''    if(op=="COOPREAD" && end(in)) return world.coop.snapshot(world.host);
    if(op=="COOPUPDATE") return world.coop.apply(id,world.host,line,world.players.at(id).level);
    if(op=="DIAG" && end(in)) {'''),
    ('world.players.erase(id);','world.coop.remove(id); world.players.erase(id);'),
    ('world.alife.host_changed();','world.alife.host_changed(); world.coop.host_changed();'),
    ('Clear Sky Together 0.10.4 |','Clear Sky Together 0.11.0 |'),
])
edit("src/bridge.h",[
    ('CST_API void cst_stop();','''// Shared session telemetry; only the host may include environment metadata.
CST_API int cst_sync_submit(const char* update);
CST_API int cst_sync_read(char* output,unsigned capacity);
CST_API void cst_stop();'''),
])
edit("src/bridge.cpp",[
    ('#include "world_state.hpp"','#include "world_state.hpp"\n#include "cst_session.hpp"'),
    ('unsigned current_self=0,current_host=0;', '''unsigned current_self=0,current_host=0;
std::string coop_pending,coop_snapshot;
bool coop_enabled=false;
uint64_t coop_generation=0;
Clock::time_point coop_received{};
void reset_coop() {coop_pending.clear();coop_snapshot.clear();coop_enabled=false;coop_received={};++coop_generation;}'''),
    ('world_result=reason;}','world_result=reason;reset_coop();}'),
    ('if(current_host!=host) { world_snapshot.clear();','if(current_host!=host) { coop_snapshot.clear();coop_pending.clear();++coop_generation; world_snapshot.clear();'),
    ('''            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});''',
     '''            if(Clock::now()>=next_coop) {
                next_coop=Clock::now()+milliseconds(500);
                std::string update; bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);enabled=coop_enabled;generation=coop_generation;update.swap(coop_pending);}
                if(enabled) {
                    if(!exchange(s.fd,update.empty()?"COOPREAD":update,reply)) {report("ERROR coop read");return;}
                    cst_sync::Snapshot snapshot;
                    const bool valid=cst_sync::parse_snapshot(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(coop_enabled&&generation==coop_generation) {
                        if(valid&&snapshot.host==current_host){coop_snapshot=reply;coop_received=Clock::now();}
                        else {coop_snapshot.clear();coop_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});'''),
    ('auto next_world=Clock::now();','auto next_world=Clock::now(); auto next_coop=Clock::now();'),
    ('pending="HIDE"; players.clear();','pending="HIDE"; players.clear(); reset_coop();'),
])
with Path("src/bridge.cpp").open("a",encoding="utf-8") as f:
    f.write("""
int cst_sync_submit(const char* input) {
    try {
        if(!input||stop)return 0;
        std::string update(input);cst_sync::Player p;cst_sync::Environment e;bool has=false;
        if(!cst_sync::parse_update(update,p,e,has))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||(has&&current_self!=current_host))return 0;
        coop_pending=std::move(update);coop_enabled=true;return 1;
    } catch(...) {return 0;}
}
int cst_sync_read(char* output,unsigned capacity) {
    try {
        std::lock_guard<std::mutex> l(data);
        if(!output||!capacity)return -1;
        if(coop_snapshot.empty()||Clock::now()-coop_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(coop_snapshot,output,capacity);
    }catch(...){return -1;}
}
""")

hook="upstream/src/xrGame/cst_engine_hook.hpp"
edit(hook,[
    ('#include "cst_world_adapter.hpp"','''#include "cst_world_adapter.hpp"
#include "cst_session.hpp"
#include "ActorCondition.h"
#include "Inventory.h"
#include "inventory_item.h"
#include "GametaskManager.h"
#include "GameTask.h"
#include "xrEngine/Environment.h"
#include "xrEngine/IGame_Persistent.h"'''),
    ('[CST 0.10.4] frame hook active:','[CST 0.11.0] frame hook active:'),
    ('    std::string hud_text;','''    std::string hud_text;
    WorldSubmit coop_submit=nullptr;
    Status coop_read=nullptr;
    std::chrono::steady_clock::time_point next_coop{};
    std::string coop_hud;
    uint64_t coop_revision=0;
    bool clock_sync=false, weather_sync=false;
    void reset_session() {coop_hud.clear();coop_revision=0;next_coop={};}
    static float normalized(float x,float upper=1.f) {return std::isfinite(x)?std::max(0.f,std::min(upper,x)):0.f;}
    void session_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!coop_submit||!coop_read||!world_role||!g_pGamePersistent||now<next_coop)return;
        next_coop=now+std::chrono::milliseconds(500);
        const int role=world_role();
        if(!role){coop_hud=" | sync: waiting";return;}
        cst_sync::Player p;
        p.map=map;
        auto& condition=actor.conditions();
        p.health=normalized(condition.GetHealth());
        p.power=normalized(condition.GetPower());
        p.radiation=normalized(condition.GetRadiation());
        p.money=actor.get_money();
        const auto& inventory=actor.inventory();
        p.count=static_cast<unsigned>(inventory.m_all.size());
        p.weight=normalized(inventory.TotalWeight(),100000.f);
        p.complete=1;
        for(auto* item:inventory.m_all) {
            if(!item){p.complete=0;break;}
            const auto* section=item->object().cNameSect().c_str();
            if(!section||!cst_sync::token(section)){p.complete=0;break;}
            ++p.items[section];
            if(p.items.size()>cst_sync::item_limit){p.complete=0;break;}
        }
        if(!p.complete)p.items.clear();
        // Inspect the actual task registry, never call task completion or Lua callbacks.
        const auto& tasks=level.GameTaskManager().GetGameTasks();
        p.task_count=static_cast<unsigned>(tasks.size());p.tasks_complete=1;
        for(const auto& task:tasks){
            const auto* key=task.task_id.c_str();
            if(!key||!task.game_task||!cst_sync::token(key)){p.tasks_complete=0;break;}
            const auto state=static_cast<unsigned>(task.game_task->GetTaskState());
            if(state>8||!p.tasks.emplace(key,state).second||p.tasks.size()>cst_sync::task_limit){p.tasks_complete=0;break;}
        }
        if(!p.tasks_complete)p.tasks.clear();
        auto& environment=g_pGamePersistent->Environment();
        cst_sync::Environment e;
        e.map=map;e.time=level.GetEnvironmentGameTime();e.factor=level.GetEnvironmentTimeFactor();
        auto weather=environment.GetWeather();
        e.weather=weather.c_str()&&cst_sync::token(weather.c_str())?weather.c_str():"unknown";
        e.fx=environment.IsWFXPlaying()?1:0;
        const auto update=cst_sync::update(p,role==2?&e:nullptr);
        coop_submit(update.c_str());
        char buf[cst_sync::capacity]{};
        cst_sync::Snapshot snapshot;
        if(coop_read(buf,sizeof(buf))<=0||!cst_sync::parse_snapshot(buf,snapshot)){
            coop_hud=" | sync: waiting";return;
        }
        coop_hud=" | sync: "+std::to_string(snapshot.players.size())+"p";
        if(snapshot.has_env) {
            coop_hud+=" | world";
            // Opt-in local testing only. No quest callbacks, inventory changes,
            // or rewinding A-Life timers. Ignore cross-map and transient weather FX.
            if(role==1&&snapshot.env.map==map) {
                const auto& host=snapshot.env;
                uint64_t target=0;
                const auto local=level.GetEnvironmentGameTime();
                if(clock_sync&&cst_sync::clock_target(host,snapshot.age_ms,local,target)){
                    level.SetEnvironmentGameTimeFactor(target,host.factor);
                    Msg("[CST] host clock corrected: %llu -> %llu",(unsigned long long)local,(unsigned long long)target);
                }
                if(weather_sync&&!host.fx&&!environment.IsWFXPlaying()&&host.weather!="unknown"&&
                   (!weather.c_str()||host.weather!=weather.c_str())&&
                   environment.WeatherCycles.find(shared_str(host.weather.c_str()))!=environment.WeatherCycles.end()){
                    environment.SetWeather(shared_str(host.weather.c_str()),true);
                    Msg("[CST] host weather applied: %s",host.weather.c_str());
                }
            }
        }
        if(coop_revision!=snapshot.revision) {
            coop_revision=snapshot.revision;
            Msg("[CST] shared revision=%llu players=%u environment=%u",(unsigned long long)snapshot.revision,(unsigned)snapshot.players.size(),snapshot.has_env?1u:0u);
            for(const auto& row:snapshot.players) {
                const auto& v=row.second;
                Msg("[CST] shared player id=%u map=%s hp=%.2f power=%.2f radiation=%.2f money=%u items=%u tasks=%u inventory_complete=%u tasks_complete=%u",
                    row.first,v.map.c_str(),v.health,v.power,v.radiation,v.money,v.count,v.task_count,v.complete,v.tasks_complete);
            }
        }
    }'''),
    ('font.reset(); hud_text.clear(); last_gate=-1;','font.reset(); hud_text.clear(); last_gate=-1; reset_session(); coop_submit=nullptr; coop_read=nullptr; clock_sync=false; weather_sync=false;'),
    ('        Msg("[CST] network bridge started");','''        coop_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_sync_submit"));
        coop_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_sync_read"));
        clock_sync=env("CST_SYNC_CLOCK")=="1";weather_sync=env("CST_SYNC_WEATHER")=="1";
        Msg("[CST] shared state transport=%d clock=%d weather=%d",(coop_submit&&coop_read)?1:0,clock_sync?1:0,weather_sync?1:0);
        Msg("[CST] network bridge started");'''),
    ('if(gate!=0) hud_text.clear();','if(gate!=0) {hud_text.clear();reset_session();}'),
    ('        world_frame(level,map.c_str(),now);','        world_frame(level,map.c_str(),now);\n        session_frame(level,*actor,map.c_str(),now);'),
    ('if(visuals) hud_text+=" | models: "+std::to_string(ready_models); }','if(visuals) hud_text+=" | models: "+std::to_string(ready_models); hud_text+=coop_hud; }'),
])
edit("src/cst_launcher.cpp",[
    ('[CST 0.10.4]','[CST 0.11.0]'),
    ('[--local] [--visual] [--prepare]','[--local] [--visual] [--prepare] [--world]'),
    ('prepare=false, specified_ip=false;','prepare=false, specified_ip=false, world=false;'),
    ('else if(arg==L"--prepare") prepare=true;','else if(arg==L"--prepare") prepare=true;\n            else if(arg==L"--world") world=true;'),
    ('if(prepare && !local)','if(world && !local) throw std::runtime_error("--world requires isolated local profiles");\n        if(prepare && !local)'),
    ('        setvar(L"CST_HUD",L"1");','        setvar(L"CST_SYNC_CLOCK",world?L"1":L"0");setvar(L"CST_SYNC_WEATHER",world?L"1":L"0");\n        setvar(L"CST_HUD",L"1");'),
    ('std::wcerr<<L"CreateProcess failed, Win32 error "<<GetLastError()<<std::endl;',
     '''const auto error=GetLastError();
            std::wcerr<<L"CreateProcess failed, Win32 error "<<error<<std::endl;
            if(error==ERROR_ELEVATION_REQUIRED)std::cerr<<"Engine requests administrator rights. Check the executable compatibility settings or start this trusted launcher with an authorized account."<<std::endl;'''),
])
runtime=Path("ci-runtime")
for role in ("HOST","GUEST"):
    source=(runtime/f"CST_LOCAL_{role}.cmd").read_bytes()
    if source.count(b"--local --visual")!=1: raise RuntimeError("local launcher anchor")
    (runtime/f"CST_LOCAL_{role}_WORLD.cmd").write_bytes(source.replace(b"--local --visual",b"--local --visual --world"))
readme=runtime/"CST_0.10.4_README.txt"
s=readme.read_text(encoding="utf-8")
s+="\n0.11.0 Shared World Foundation: COOPUPDATE/COOPREAD transport carries individual health, stamina, radiation, money, inventory sections/counts, root quest states and host environment. Inventory and quests are read-only; no duplication, trade or shared quest completion. Up to 48 distinct inventory sections and 32 quest IDs per player; overflow is flagged incomplete, not silently truncated. New WORLD launchers apply host regular weather and forward clock corrections only on the same map, in isolated test profiles. No backwards clock jumps, no correction over six game hours, no shared emission or AI. Back up profiles first. HUD sync: 2p indicates two live telemetry records. See per-player log entries. Engine behavior needs a manual two-window test.\n"
(runtime/"CST_0.11.0_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
shutil.copyfile("ci/session_test.py","tests/session_test.py")
print("CST 0.11.0 shared session overlay applied")
