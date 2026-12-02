"""CST 0.50.2: native server browser."""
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
copyfile("ci/cst_native_probe.inc","src/cst_native_probe.inc")
edit(gui,'#include "cst_native_handoff.inc"','#include "cst_native_handoff.inc"\n#include "cst_native_probe.inc"')
edit(gui,'    if(argc>=2&&(std::wstring(argv[1])==L"--native-check"||std::wstring(argv[1])==L"--native-launch")){',
    '''    if(argc>=2&&std::wstring(argv[1])==L"--native-probe"){
        int result=1;try{result=native_probe(argc,argv);}catch(...){}
        LocalFree(argv);return result;
    }
    if(argc>=2&&(std::wstring(argv[1])==L"--native-check"||std::wstring(argv[1])==L"--native-launch")){''')
edit(header,'    bool m_cst_abandoned=false;',
    '''    bool m_cst_abandoned=false;
    void* m_cst_probe=nullptr;
    void* m_cst_probe_pipe=nullptr;
    unsigned long long m_cst_probe_started=0,m_cst_probe_checked=0;
    std::string m_cst_detail,m_cst_browser_message;
    std::vector<cst_native::ServerRow> m_cst_server_rows;
    const cst_native::ServerRow* CstServer(const std::string& ip) const;
    void CstRefresh();
    void CstStopProbe();
    void CstPollProbe();''')
edit(menu,'    if(m_cst_check)CloseHandle(m_cst_check);',
    '    CstStopProbe();\n    if(m_cst_check)CloseHandle(m_cst_check);')
edit(menu,'    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;',
    '    CstStopProbe();\n    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;')
edit("src/cst_server_browser.hpp",'version="0.50.1"','version="0.50.2"')
edit("src/cst_coop_menu.cpp","0.50.1","0.50.2",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.50.1",','row("CLEAR SKY TOGETHER 0.50.2",')
edit(hook,"[CST 0.50.1] frame hook active:","[CST 0.50.2] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.50.1","0.50.2")
old=Path("ci-runtime/CST_0.50.1_README.txt")
new=old.with_name("CST_0.50.2_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.50.1 - Native Menu UX","0.50.2 - Native Server Browser",1)+"""

Native Server Browser: live saved-server status, campaign, map, players,
request latency, version and availability, refresh and details.
SDL clipboard compatibility fix. Source changes do not trigger builds.
See NATIVE_SERVER_BROWSER_052.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.50.1","0.50.2")+
    "\n0.50.2: внутриигровой браузер серверов, пинг, карта, кампания, игроки и статус; исправление SDL.\n",encoding="utf-8")
copyfile("ci/NATIVE_SERVER_BROWSER_052.md","ci-runtime/NATIVE_SERVER_BROWSER_052.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.50.2 Native Server Browser overlay applied")
