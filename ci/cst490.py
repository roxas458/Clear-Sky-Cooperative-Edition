"""CST 0.49.0: beta stabilization and release evidence."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
# Earlier overlays copy the stabilized headers and extended regressions.
# Apply the new connection-scoped pre-JOIN budget to the lab wire path.
edit(server,'reply=cst_replication_lab.request(lab_connection.id,line);',
    'reply=lab_connection.request(line);')
edit("src/cst_server_browser.hpp",'version="0.48.0"','version="0.49.0"')
edit("src/cst_coop_menu.cpp","0.48.0","0.49.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.48.0",','row("CLEAR SKY TOGETHER 0.49.0",')
edit(hook,"[CST 0.48.0] frame hook active:","[CST 0.49.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.48.0","0.49.0")
old=Path("ci-runtime/CST_0.48.0_README.txt")
new=old.with_name("CST_0.49.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.48.0 - Multiplayer Expansion","0.49.0 - Beta Stabilization",1)+"""

Beta Stabilization: invalidate unloaded authority, bind character
telemetry to actor binding and life state, limit pre-JOIN lab requests,
and collect generated-source audit evidence. Extended regression tests.
No gameplay capacity expansion or beta certification.
See BETA_STABILIZATION_049.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.48.0","0.49.0")+
    "\n0.49.0: исправления полномочий незагруженного мира, состояния персонажа и лимитов сетевой лаборатории; аудит генерации исходников.\n",encoding="utf-8")
copyfile("ci/BETA_STABILIZATION_049.md","ci-runtime/BETA_STABILIZATION_049.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.49.0 Beta Stabilization overlay applied")
