"""CST 0.64.6: shared environment."""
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
# Environment policy uses the existing host-only COOP and DYN feeds.
for dst in (Path("src"),root):
    copyfile("ci/cst_environment_sync.hpp",dst/"cst_environment_sync.hpp")
copyfile("ci/environment_sync_test.cpp","tests/environment_sync_test.cpp")
bridge=Path("src/bridge.cpp")
edit(bridge,'#include "cst_dynamic_world.hpp"','#include "cst_dynamic_world.hpp"\n#include "cst_environment_sync.hpp"')
edit(bridge,'''        if(coop_snapshot.empty()||Clock::now()-coop_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(coop_snapshot,output,capacity);''',
    '''        const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-coop_received).count();
        if(coop_snapshot.empty()||elapsed<0||elapsed>4000){output[0]=0;return 0;}
        const auto aged=cst_environment::aged_coop(coop_snapshot,static_cast<unsigned>(elapsed));
        if(aged.empty()){output[0]=0;return 0;}
        return copy_world(aged,output,capacity);''')
edit(hook,'#include "cst_dynamic_world.hpp"','#include "cst_dynamic_world.hpp"\n#include "cst_environment_sync.hpp"')
edit(hook,'    uint64_t coop_revision=0;','    uint64_t coop_revision=0;\n    cst_environment::ClockGate environment_gate;')
# CST 0.18.0 added stash_reset(); preserve it when invalidating the environment gate.
edit(hook,'void reset_session() {stash_reset();reset_party_view();coop_hud.clear();','void reset_session() {environment_gate.clear();stash_reset();reset_party_view();coop_hud.clear();')
edit(hook,'if(!role){coop_hud=" | sync: waiting";return;}','if(!role){environment_gate.clear();coop_hud=" | sync: waiting";return;}')
edit(hook,'            coop_hud=" | sync: waiting";return;','            environment_gate.clear();coop_hud=" | sync: waiting";return;')
edit(hook,'        if(snapshot.has_env) {','''        const bool environment_confirmed=role==1&&!Device.Paused()&&environment_gate.accept(snapshot,map,now);
        if(role!=1||Device.Paused())environment_gate.clear();
        if(snapshot.has_env) {''')
edit(hook,'            if(role==1&&snapshot.env.map==map) {','            if(environment_confirmed&&snapshot.env.map==map) {')
edit(hook,'if(clock_sync&&cst_sync::clock_target(host,snapshot.age_ms,local,target)){',
    'if(clock_sync&&!environment.IsWFXPlaying()&&cst_sync::clock_target(host,snapshot.age_ms,local,target)){')
# Existing visual FX remains opt-in via cst_dynamic fx on. No script trigger,
# anomaly damage manipulation, backward time jump or forced effect stop.
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_environment_sync_test tests/environment_sync_test.cpp)\nadd_test(NAME shared_environment COMMAND cst_environment_sync_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.5"','version="0.64.6"')
edit("src/cst_coop_menu.cpp","0.64.5","0.64.6",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.5",','row("CLEAR SKY TOGETHER 0.64.6",')
edit(hook,"[CST 0.64.5] frame hook active:","[CST 0.64.6] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.5","0.64.6")
old=Path("ci-runtime/CST_0.64.5_README.txt")
new=old.with_name("CST_0.64.6_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.5 - Shared Squads","0.64.6 - Shared Environment",1)+"""

Shared Environment: bridge cache age accounting, distinct host clock
and weather confirmation, guarded visual FX confirmation and anomaly
state comparison. No shared anomaly or emission scripts.
See SHARED_ENVIRONMENT_0646.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.5","0.64.6")+
    "\n0.64.6: подтверждение времени и погоды хоста, учёт возраста сетевых данных, диагностика аномалий и погодных эффектов.\n",encoding="utf-8")
copyfile("ci/SHARED_ENVIRONMENT_0646.md","ci-runtime/SHARED_ENVIRONMENT_0646.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.6 Shared Environment overlay applied")
