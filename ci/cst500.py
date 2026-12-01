"""CST 0.50.0: Cooperative Beta candidate and connection diagnostics."""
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
copyfile("ci/cst_beta_menu.inc","src/cst_beta_menu.inc")
edit(gui,'#include "cst_browser_menu.inc"','#include "cst_browser_menu.inc"\n#include "cst_beta_menu.inc"')
edit(gui,'BROWSER_REMOVE, BROWSER_REFRESH };','BROWSER_REMOVE, BROWSER_REFRESH, BETA_CHECK };')
edit(gui,'    if(m==Mode::Join&&!browser_join_ok(ip))return;',
    '    if(m==Mode::Join&&!beta_join_ok(ip))return;')
edit(gui,'    browser_tick();','    browser_tick();\n    beta_tick();')
edit(gui,'            browser_load();browser_refresh();',
    '''            control(L"BUTTON",L"Check connection",WS_TABSTOP,20,582,525,32,BETA_CHECK);
            browser_load();browser_refresh();''')
edit(gui,'            if(LOWORD(wp)==BROWSER_ADD)browser_add();',
    '''            if(LOWORD(wp)==BETA_CHECK)beta_probe(ascii(get(address)));
            else if(LOWORD(wp)==BROWSER_ADD)browser_add();''')
edit(gui,'590,635,nullptr','590,680,nullptr')
edit(gui,'CLEAR SKY TOGETHER  /  0.49.0','CLEAR SKY TOGETHER BETA  /  0.49.0')
edit(root/"ui/UIMMShniaga.cpp",'st->SetText("Cooperative");','st->SetText("Cooperative Beta");')
edit("src/cst_server_browser.hpp",'version="0.49.0"','version="0.50.0"')
edit("src/cst_coop_menu.cpp","0.49.0","0.50.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.49.0",','row("CLEAR SKY TOGETHER 0.50.0",')
edit(hook,"[CST 0.49.0] frame hook active:","[CST 0.50.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.49.0","0.50.0")
old=Path("ci-runtime/CST_0.49.0_README.txt")
new=old.with_name("CST_0.50.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.49.0 - Beta Stabilization","0.50.0 - Cooperative Beta",1)+"""

Cooperative Beta candidate: connection diagnostics and fresh SERVERINFO
compatibility check in the native cooperative setup window, offline
ZIP verification and beta test instructions. This is still experimental:
four gameplay slots, no dedicated world, no validated gameplay.
See COOPERATIVE_BETA_050.md. Automatic builds on pushes to the development
branch; manual workflow dispatch remains available.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.49.0","0.50.0")+
    "\n0.50.0: кандидат на бета-релиз: диагностика подключения, проверка совместимости и архива, инструкция тестирования.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_BETA_050.md","ci-runtime/COOPERATIVE_BETA_050.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.50.0 Cooperative Beta candidate overlay applied")
