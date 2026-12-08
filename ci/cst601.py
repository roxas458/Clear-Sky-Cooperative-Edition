"""CST 0.60.1: session stabilization."""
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
# The previous overlay copies the revised pre-session sources.
edit(server,'access_verb=="PREENTER"||access_verb=="PREABORT"', 'access_verb=="PREENTER"||access_verb=="PRECOMMIT"||access_verb=="PREABORT"',2)
edit(header,'    bool m_cst_room_pending=false;',
    '''    bool m_cst_room_pending=false;
    unsigned m_cst_room_phase=0;
    unsigned long long m_cst_room_sent=0;
    std::string m_cst_room_args;''')
# Expired clients must reconnect instead of holding a dead control socket.
edit(server,'else reply=cst_pre_room.request(pre.id,line);',
    '''else{
                        reply=cst_pre_room.request(pre.id,line);
                        if(reply=="ERR pre_member")disconnect_after_reply=true;
                    }''')
edit("src/cst_server_browser.hpp",'version="0.60.0"','version="0.60.1"')
edit("src/cst_coop_menu.cpp","0.60.0","0.60.1",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.60.0",','row("CLEAR SKY TOGETHER 0.60.1",')
edit(hook,"[CST 0.60.0] frame hook active:","[CST 0.60.1] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.60.0","0.60.1")
old=Path("ci-runtime/CST_0.60.0_README.txt")
new=old.with_name("CST_0.60.1_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.60.0 - Next Generation Cooperative","0.60.1 - Session Stabilization",1)+"""

Session Stabilization: distinct prepare and commit, explicit launch
acknowledgement, stale member leases, revision validation, timeouts
and manual retry in the main menu. Restart remains necessary.
See SESSION_STABILIZATION_061.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.60.0","0.60.1")+
    "\n0.60.1: подтверждение перехода сервером, очистка зависших участников, повторное подключение и тайм-ауты.\n",encoding="utf-8")
copyfile("ci/SESSION_STABILIZATION_061.md","ci-runtime/SESSION_STABILIZATION_061.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.60.1 Session Stabilization overlay applied")
