"""CST 0.28.0: reuse engine buffers, bounded census, avoid duplicate parsing."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):copyfile("ci/cst_engine_opt.hpp",dst/"cst_engine_opt.hpp")
copyfile("ci/cst_dynamic_world_hook_280.inc",root/"cst_dynamic_world_hook.inc")
edit(hook,'#include "cst_dynamic_world.hpp"','#include "cst_dynamic_world.hpp"\n#include "cst_engine_opt.hpp"')
edit(hook,'    HMODULE module=nullptr;','''    HMODULE module=nullptr;
    cst_engine_opt::Scratch world_scratch,zone_scratch,story_scratch,dynamic_scratch;
    cst_engine_opt::Timings perf_zone,perf_story,perf_dynamic;''')
# All these reads are synchronous on the game thread. Keep distinct
# subsystem buffers; release them when the hook shuts down.
edit(hook,"std::vector<char> snapshot(cst_adapter::capacity);","auto& snapshot=world_scratch.get(cst_adapter::capacity);",2)
edit(hook,"std::vector<char> buf(cst_zone::capacity);","auto& buf=zone_scratch.get(cst_zone::capacity);")
edit(hook,"std::vector<char> buf(cst_story::capacity);","auto& buf=story_scratch.get(cst_story::capacity);")
edit(hook,"    void shutdown() {","""    void shutdown() {
        world_scratch.release();zone_scratch.release();story_scratch.release();dynamic_scratch.release();
        perf_zone={};perf_story={};perf_dynamic={};""")
edit(hook,"        next_story=now+std::chrono::milliseconds(750);",
    "        next_story=now+std::chrono::milliseconds(750);\n        cst_engine_opt::Measure measure(perf_story);")
edit(hook,"        next_zone=now+std::chrono::milliseconds(750);\n        const int role=world_role();",
    "        next_zone=now+std::chrono::milliseconds(750);\n        cst_engine_opt::Measure measure(perf_zone);\n        const int role=world_role();")
edit(hook,'            row("RPC time includes server work.");','''            const auto timing=[&](const char* name,const cst_engine_opt::Timings& t){
                row(std::string(name)+" us avg/peak: "+std::to_string(t.mean())+"/"+std::to_string(t.peak_us)+
                    " n="+std::to_string(t.calls));
            };
            timing("Story",perf_story);timing("Zone",perf_zone);timing("Dynamic",perf_dynamic);
            row("RPC time includes server work.");''')
# Store age metadata atomically with the already-validated dynamic wire
# snapshot. No full world parse on the game-thread DLL read path.
edit(bridge,'#include "cst_dynamic_world.hpp"','#include "cst_dynamic_world.hpp"\n#include "cst_engine_opt.hpp"')
edit(bridge,"std::string dynamic_pending,dynamic_snapshot;",
    "std::string dynamic_pending,dynamic_snapshot;\ncst_engine_opt::DynamicAge dynamic_age;")
edit(bridge,"dynamic_pending.clear();dynamic_snapshot.clear();dynamic_enabled=false;",
    "dynamic_pending.clear();dynamic_snapshot.clear();dynamic_age={};dynamic_enabled=false;")
edit(bridge,"if(valid&&(!v.host||v.host==current_host)){",
    "if(valid&&(!v.host||v.host==current_host)&&dynamic_age.set(reply,v.host,v.age_ms)){")
edit(bridge,"dynamic_snapshot.clear();dynamic_received={};",
    "dynamic_snapshot.clear();dynamic_age={};dynamic_received={};",2)
edit(bridge,'''        cst_dynamic::Snapshot s;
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
        return copy_world(fresh,output,capacity);''','''        const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-dynamic_received).count();
        std::string fresh;
        if(!dynamic_age.fresh(dynamic_snapshot,elapsed,fresh)){output[0]=0;return 0;}
        return copy_world(fresh,output,capacity);''')
edit(hook,'row("CLEAR SKY TOGETHER 0.27.0",','row("CLEAR SKY TOGETHER 0.28.0",')
edit(hook,"[CST 0.27.0] frame hook active:","[CST 0.28.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.27.0","0.28.0")
copyfile("ci/engine_opt_test.cpp","tests/engine_opt_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_engine_opt_test tests/engine_opt_test.cpp)\nadd_test(NAME engine_optimization COMMAND cst_engine_opt_test)\n")
old=Path("ci-runtime/CST_0.27.0_README.txt")
new=old.with_name("CST_0.28.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.27.0 - Advanced Save System","0.28.0 - Engine Optimization",1)+"""

Engine Optimization: reusable game-thread scratch buffers for world,
zone, story and dynamic snapshots; lazily allocated and released on hook
shutdown. This trades retained scratch capacity for fewer allocations
and repeated zero fills. Dynamic loaded-map census retains at most
1024 eligible rows as it scans, using the same overflow priority and
ID ordering; incomplete census remains incomplete. No objects are skipped
before inspection, and native correction limits remain unchanged.
The bridge records age metadata with the validated dynamic snapshot;
game-thread reads update age without a duplicate full parse under lock.
Original expiry limits and hostless response behavior remain.
F9 / Network shows observed story, zone and dynamic hook call counts,
mean and peak microseconds (including capture/parse/compare as applicable).
These are per-hook measurements, not FPS or total frame time.
No change to the original A-Life scheduler, NPC authority, save format,
or game graphics settings. Windows build and in-game profiling pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.27.0","0.28.0")+
    "\n0.28.0: повторное использование буферов, ограниченный отбор объектов, "
    "без повторного разбора динамического снимка в DLL, замеры времени CST в F9 / Network. "
    "Прирост FPS пока не измерен. Сборка вручную.\n",encoding="utf-8")
print("CST 0.28.0 Engine Optimization overlay applied")
