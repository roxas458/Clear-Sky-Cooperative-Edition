"""CST 0.42.0: targeted stabilization and generated source invariants."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
# The original server already reserves a connection count before spawning
# a worker and decrements it on every normal exit or thread creation failure.
# Keep one admission counter, not a second handler-side gate that can leak it.
edit(server,'if(connections.load()>=(designated_host.empty()?4u:8u)) { send_line(fd,"ERR full"); close_sock(fd); continue; }',
    'if(connections.load()>=cst_admin::socket_limit) { close_sock(fd); continue; }')
edit(server,'listen(listener.fd,8)','listen(listener.fd,static_cast<int>(cst_admin::socket_limit))')
# Legacy integration used socket admission as the four-player limit.
# Status connections no longer count as joined players. Send an explicit
# fifth JOIN and require the unchanged gameplay capacity rejection.
edit("tests/integration.py",
    "e,ef=connect(); assert ef.readline().decode().strip() == 'ERR full'",
    "e,ef=connect(); e.sendall(b'JOIN Overflow\\n'); assert ef.readline().decode().strip() == 'ERR full'")
# Do not leave an unlimited number of idle sockets holding all slots.
# Existing large checkpoint transfer timeouts are unchanged in the bridge.
edit(server,'    Socket sock(fd); low_latency(fd); unsigned id=0;',
    '''    Socket sock(fd); low_latency(fd); unsigned id=0;
#ifdef _WIN32
    const DWORD cst_idle_timeout=120000;
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&cst_idle_timeout),sizeof(cst_idle_timeout));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&cst_idle_timeout),sizeof(cst_idle_timeout));
#else
    const timeval cst_idle_timeout{120,0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&cst_idle_timeout,sizeof(cst_idle_timeout));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&cst_idle_timeout,sizeof(cst_idle_timeout));
#endif''')
# Preserve normal page navigation; guard indices before dereferencing.
menu=root/"ui/UIMMShniaga.cpp"
edit(menu,'    delete_data(*lst);\n\n    CUIXml tmp_xml;',
    '    if(!lst)return;\n    delete_data(*lst);\n\n    CUIXml tmp_xml;')
for buttons in ("m_buttons","m_buttons_new","m_buttons_new_network"):
    edit(menu,f"    SelectBtn({buttons}[0]);",
        f"    m_selected=nullptr; m_selected_btn=-1;\n    if(!{buttons}.empty())SelectBtn({buttons}[0]);")
edit(menu,'    R_ASSERT(btn >= 0);\n    if (epi_main == m_page)',
    '    if(btn<0||btn>=BtnCount())return;\n    if (epi_main == m_page)')
edit(menu,'void CUIMMShniaga::OnBtnClick()\n{',
    'void CUIMMShniaga::OnBtnClick()\n{\n    if(!m_selected||m_selected_btn<0||m_selected_btn>=BtnCount())return;')
edit("src/cst_server_browser.hpp",'version="0.41.0"','version="0.42.0"')
edit("src/cst_coop_menu.cpp","0.41.0","0.42.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.41.0",','row("CLEAR SKY TOGETHER 0.42.0",')
edit(hook,"[CST 0.41.0] frame hook active:","[CST 0.42.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.41.0","0.42.0")
old=Path("ci-runtime/CST_0.41.0_README.txt")
new=old.with_name("CST_0.42.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.41.0 - Server Administration","0.42.0 - Architecture Stabilization",1)+"""

Architecture Stabilization: serialize SERVERINFO with world state,
unify connection admission at accept (48 TCP sockets, four gameplay
players), reserve the final named-campaign slot for its absent host,
add socket idle/send timeouts, safe native menu selection and generated-source invariants.
Credential package regression and real TCP lifecycle regressions added.
This is a targeted source review, not a successful build or proof of
native gameplay. Last confirmed gameplay build remains 0.30.0.
See ARCHITECTURE_STABILIZATION_042.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.41.0","0.42.0")+
    "\n0.42.0: исправления синхронизации списка серверов, допуска TCP и резерва слота хоста; "
    "регрессии перед ручной сборкой. Единый игровой мир ещё не подтверждён.\n",encoding="utf-8")
copyfile("ci/ARCHITECTURE_STABILIZATION_042.md","ci-runtime/ARCHITECTURE_STABILIZATION_042.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.42.0 Architecture Stabilization overlay applied")
