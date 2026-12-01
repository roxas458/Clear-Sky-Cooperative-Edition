"""CST 0.20.0: dynamic world census, stable door correction, optional visual WFX."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_dynamic_world.hpp",dst/"cst_dynamic_world.hpp")
copyfile("ci/cst_dynamic_world_hook.inc",root/"cst_dynamic_world_hook.inc")

# New protocol is separate from the legacy 64-object INTER snapshot.
# Old interaction commands and clients retain their original wire format.
edit(server,'#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_dynamic_world.hpp"')
edit(server,'    cst_inter::Store interactions;','    cst_inter::Store interactions;\n    cst_dynamic::Store dynamic_world;')
# These three sites cover host map change, HIDE, and host disconnect.
edit(server,'world.interactions.clear();','world.interactions.clear();world.dynamic_world.clear();',3)
edit(server,'    if(op=="INTERREAD" && end(in))',
    '''    if(op=="DYNREAD" && end(in))return world.dynamic_world.view(world.host,world.players.at(id).level);
    if(op=="DYNPUT")return world.dynamic_world.submit(id,world.host,world.players.at(id).level,in);
    if(op=="INTERREAD" && end(in))''')
edit(bridge,'#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_dynamic_world.hpp"')
edit(bridge,'void reset_inter(){reset_story();','''std::string dynamic_pending,dynamic_snapshot;
bool dynamic_enabled=false;
uint64_t dynamic_generation=0;
Clock::time_point dynamic_received{};
void reset_dynamic(){
    dynamic_pending.clear();dynamic_snapshot.clear();dynamic_enabled=false;
    dynamic_received={};++dynamic_generation;
}
void reset_inter(){reset_dynamic();reset_story();''')
edit(bridge,'auto next_party=Clock::now()+milliseconds(300);',
    'auto next_party=Clock::now()+milliseconds(300);\n        auto next_dynamic=Clock::now()+milliseconds(650);')
edit(bridge,'const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD";',
    'const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD"||cmd.rfind("DYNPUT ",0)==0||cmd=="DYNREAD";')
edit(bridge,'            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(35),[]{return stop.load();});',
    '''            if(Clock::now()>=next_dynamic){
                next_dynamic=Clock::now()+milliseconds(1000);
                std::string scan;bool enabled=false;uint64_t generation=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    enabled=dynamic_enabled&&!hide_pending;generation=dynamic_generation;
                    if(enabled)scan.swap(dynamic_pending);
                }
                if(enabled){
                    if(!scan.empty()&&self==host){
                        if(!exchange(s.fd,scan,reply)){report("ERROR dynamic upload");return;}
                        if(reply!="OK DYNPUT"){
                            std::lock_guard<std::mutex> l(data);
                            if(generation==dynamic_generation){dynamic_snapshot.clear();dynamic_received={};}
                        }
                    }
                    if(!exchange(s.fd,"DYNREAD",reply)){report("ERROR dynamic read");return;}
                    cst_dynamic::Snapshot v;const bool valid=cst_dynamic::parse(reply,v);
                    std::lock_guard<std::mutex> l(data);
                    if(dynamic_enabled&&generation==dynamic_generation&&!hide_pending){
                        if(valid&&(!v.host||v.host==current_host)){
                            dynamic_snapshot=reply;dynamic_received=Clock::now();
                        }else {dynamic_snapshot.clear();dynamic_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(35),[]{return stop.load();});''')
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_dynamic_enable();
CST_API int cst_dynamic_submit(const char* scan);
CST_API int cst_dynamic_read(char* output,unsigned capacity);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write(r'''
int cst_dynamic_enable(){
    try{
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        dynamic_enabled=true;return 1;
    }catch(...){return 0;}
}
int cst_dynamic_submit(const char* input){
    try{
        if(!input||stop)return 0;
        std::string text(input),op;
        if(text.size()>=cst_dynamic::capacity||text.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::istringstream in(text);in.imbue(std::locale::classic());
        cst_dynamic::World w;
        if(!(in>>op)||op!="DYNPUT"||!cst_dynamic::read(in,w)||!cst_dynamic::end(in)||w.map=="-")return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host||hide_pending)return 0;
        dynamic_enabled=true;dynamic_pending=std::move(text);return 1;
    }catch(...){return 0;}
}
int cst_dynamic_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        std::lock_guard<std::mutex> l(data);
        if(stop||hide_pending||dynamic_snapshot.empty()||
           Clock::now()-dynamic_received>milliseconds(1500)){output[0]=0;return 0;}
        // Account for time spent cached in the bridge, not just age at
        // server serialization, before allowing a native visual FX start.
        cst_dynamic::Snapshot s;
        if(!cst_dynamic::parse(dynamic_snapshot,s)){output[0]=0;return 0;}
        if(!s.host)return copy_world(dynamic_snapshot,output,capacity);
        const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-dynamic_received).count();
        if(elapsed+int64_t(s.age_ms)>4000){output[0]=0;return 0;}
        const auto begin=dynamic_snapshot.find(' ');
        const auto rev_end=dynamic_snapshot.find(' ',begin+1);
        const auto host_end=dynamic_snapshot.find(' ',rev_end+1);
        const auto age_end=dynamic_snapshot.find(' ',host_end+1);
        if(age_end==std::string::npos)return -1;
        const std::string fresh=dynamic_snapshot.substr(0,host_end+1)+
            std::to_string(s.age_ms+elapsed)+dynamic_snapshot.substr(age_end);
        return copy_world(fresh,output,capacity);
    }catch(...){return -1;}
}
''')

edit(hook,'#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_dynamic_world.hpp"\n#include "Artefact.h"')
edit(hook,'    void interactions_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){',
    '''#include "cst_dynamic_world_hook.inc"
    void interactions_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){''')
edit(hook,'void reset_interactions(){inter_view={};',
    'void reset_interactions(){reset_dynamic_view();inter_view={};')
# Retain legacy fallback if new DLL exports are absent. When available use
# confirmed consecutive dynamic snapshots, with non-story/local door checks.
edit(hook,'if(doors_enabled&&cst_inter::may_apply(here,host)){',
    'if(doors_enabled&&!dynamic_read&&cst_inter::may_apply(here,host)){')
edit(hook,'inter_enable=nullptr;inter_submit=nullptr;inter_read=nullptr;interactions_enabled=false;',
    'dynamic_enable=nullptr;dynamic_submit=nullptr;dynamic_read=nullptr;inter_enable=nullptr;inter_submit=nullptr;inter_read=nullptr;interactions_enabled=false;')
edit(hook,'        inter_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_interact_enable"));',
    '''        dynamic_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_dynamic_enable"));
        dynamic_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_dynamic_submit"));
        dynamic_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_dynamic_read"));
        inter_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_interact_enable"));''')
edit(hook,'        interactions_frame(level,*actor,map.c_str(),now);',
    '        interactions_frame(level,*actor,map.c_str(),now);\n        dynamic_frame(level,*actor,map.c_str(),now);')
edit(hook,'+inter_hud+story_hud', '+inter_hud+dynamic_hud+story_hud')
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
void cst_dynamic_console(const char* args){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.dynamic_console(args);
#endif
}
''')
con=root/"console_commands.cpp"
edit(con,'void cst_stash_console(const char* args);','''void cst_dynamic_console(const char* args);
class CCC_CST_Dynamic final : public IConsole_Command {
public:
    explicit CCC_CST_Dynamic(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_dynamic_console(args);}
};
void cst_stash_console(const char* args);''')
edit(con,'    CMD1(CCC_CST_Stash,"cst_stash");',
    '    CMD1(CCC_CST_Stash,"cst_stash");\n    CMD1(CCC_CST_Dynamic,"cst_dynamic");')

edit(hook,"[CST 0.19.0] frame hook active:","[CST 0.20.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.19.0","0.20.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire"):
    edit(f"tests/{name}_test.py","0.19.0","0.20.0")
p=Path("ci/campaign_sync_wire_test.py")
Path("tests/campaign_sync_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.19.0","0.20.0"),encoding="utf-8")
copyfile("ci/dynamic_world_test.cpp","tests/dynamic_world_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_dynamic_world_test tests/dynamic_world_test.cpp)\nadd_test(NAME dynamic_world COMMAND cst_dynamic_world_test)\n")
old=Path("ci-runtime/CST_0.19.0_README.txt")
new=old.with_name("CST_0.20.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.19.0 - Story Together","0.20.0 - Dynamic World",1)+"""

Dynamic World: host loaded-map census, up to 1024 eligible objects,
including zones, animated doors, containers, artefacts and loose items.
Container composition fingerprints compare item sections, not full
inventory or unique item identity. Missing/unavailable/ambiguous objects
are diagnostics; disappearance from a scan is not proof of deletion.
The latest 48 object events describe host changes in a loaded map scope.
Native non-story paused door correction uses two adjacent stable host
snapshots, identity checks and player clearance, up to eight per update.
Weather FX name and remaining game time are reported. Optional visual FX
start via the locally installed native weather effect, only in a compatible
cycle and with no active local effect. No forced stop, no emission script
or gameplay damage synchronization. WFX start is OFF by default; enable
with cst_dynamic fx on in an isolated test session. Existing ordinary
clock/weather options remain unchanged.
cst_dynamic status / events / fx on / fx off / help.
No automatic artefact creation/deletion, anomaly gameplay control,
container contents mutation or global multi-map world authority.
Windows compilation and real two-PC tests remain pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.19.0","0.20.0")+
    "\n0.20.0: снимки загруженного мира, аномалии, артефакты, предметы, состав тайников, "
    "сверка состояния дверей и журнал событий. cst_dynamic status / events. "
    "Визуальные погодные эффекты: cst_dynamic fx on (экспериментально, по умолчанию выключено). "
    "Сборка вручную.\n",encoding="utf-8")
print("CST 0.20.0 Dynamic World overlay applied")
