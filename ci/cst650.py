"""CST 0.65.0: Cooperative Campaign, first host-side story startup.

The runtime and checkpoint transfer integrations are built by cst648.py.
Keep the historical overlay chain intact and advance the generated build
identity here, so all binaries, readiness tests and package metadata agree.
"""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
edit("src/cst_server_browser.hpp",'version="0.64.8"','version="0.65.0"')
edit("src/cst_coop_menu.cpp","0.64.8","0.65.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.8",','row("CLEAR SKY TOGETHER 0.65.0",')
edit(hook,"[CST 0.64.8] frame hook active:","[CST 0.65.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.8","0.65.0")
old=Path("ci-runtime/CST_0.64.8_README.txt")
new=old.with_name("CST_0.65.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.8 - World Persistence","0.65.0 - Cooperative Campaign",1)+"""

Cooperative Campaign: explicitly authorized first start of the original
story on a newly created local host. Guests do not automatically start an
independent introduction. Published checkpoints continue to use validated
pre-game transfer and native loading. Shared cutscenes, synchronized first
spawn, live joining and automatic first checkpoint publication are not
implemented. Use trusted LAN and disposable profiles. See COOPERATIVE_CAMPAIGN_0650.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.8","0.65.0",1)+
    "\n0.65.0: первый запуск сюжета только у хоста новой кампании; общая контрольная точка для продолжения.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_CAMPAIGN_0650.md","ci-runtime/COOPERATIVE_CAMPAIGN_0650.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.0 Cooperative Campaign overlay applied")
