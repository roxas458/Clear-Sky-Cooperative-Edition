"""CST 0.62.0: native actor lifecycle."""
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
# The revised registry and historical tests are copied by cst340.py.
# ACTORLIFE reports last observed identity even when no renderable actor exists.
edit(server,'    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();',
    '''    if(op=="ACTORLIFE")return end(in)?world.actor_registry.lifecycle():"ERR actor_life_arguments";
    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();''')
# Existing STATE4 and bridge ABI carry a new binding at every life transition.
# The historical render proxy path already resets interpolation and model
# attempts on changed bindings; no forced creation of a remote CActor.
edit("src/cst_server_browser.hpp",'version="0.61.0"','version="0.62.0"')
edit("src/cst_coop_menu.cpp","0.61.0","0.62.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.61.0",','row("CLEAR SKY TOGETHER 0.62.0",')
edit(hook,"[CST 0.61.0] frame hook active:","[CST 0.62.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.61.0","0.62.0")
old=Path("ci-runtime/CST_0.61.0_README.txt")
new=old.with_name("CST_0.62.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.61.0 - Seamless Session","0.62.0 - Native Actor Lifecycle",1)+"""

Native Actor Lifecycle: distinct generation for death, recovery, hidden
or expired observation and map change. Stable campaign participant IDs
remain separate from transport and native instance IDs. STATE4 updates
existing presentation proxies; no remote native CActor spawning yet.
See NATIVE_ACTOR_LIFECYCLE_062.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.61.0","0.62.0")+
    "\n0.62.0: жизненный цикл наблюдаемых персонажей, обновление сетевых привязок и восстановление идентичности участника.\n",encoding="utf-8")
copyfile("ci/NATIVE_ACTOR_LIFECYCLE_062.md","ci-runtime/NATIVE_ACTOR_LIFECYCLE_062.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.62.0 Native Actor Lifecycle overlay applied")
