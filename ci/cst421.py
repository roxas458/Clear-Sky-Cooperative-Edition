"""CST 0.42.1: versioned build stabilization, without new gameplay mechanics."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
edit("src/cst_server_browser.hpp",'version="0.42.0"','version="0.42.1"')
edit("src/cst_coop_menu.cpp","0.42.0","0.42.1",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.42.0",','row("CLEAR SKY TOGETHER 0.42.1",')
edit(hook,"[CST 0.42.0] frame hook active:","[CST 0.42.1] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.42.0","0.42.1")
old=Path("ci-runtime/CST_0.42.0_README.txt")
new=old.with_name("CST_0.42.1_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.42.0 - Architecture Stabilization","0.42.1 - Build Stabilization",1)+"""

Build Stabilization: remove duplicate POSEACTOR RTT classification,
bounded protocol-based startup checks in CI, generated-source manifest
and a manual source-only workflow option. No new gameplay features.
The full Windows compile and in-game validation are still required.
See BUILD_STABILIZATION_0421.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.42.0","0.42.1")+
    "\n0.42.1: отдельная ручная проверка генерации исходников, проверка версии сервера по протоколу и исправление повторной классификации POSEACTOR.\n",encoding="utf-8")
copyfile("ci/BUILD_STABILIZATION_0421.md","ci-runtime/BUILD_STABILIZATION_0421.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.42.1 Build Stabilization overlay applied")
