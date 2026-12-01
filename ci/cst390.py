"""CST 0.39.0: read-only private server browser for explicit saved endpoints."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
for name in ("cst_server_browser.hpp","cst_browser_win.hpp"):
    copyfile("ci/"+name,"src/"+name)
copyfile("ci/cst_browser_menu.inc","src/cst_browser_menu.inc")
copyfile("ci/server_browser_test.cpp","tests/server_browser_test.cpp")
edit(server,'#include "cst_shared_saves.hpp"','#include "cst_shared_saves.hpp"\n#include "cst_server_browser.hpp"')
# The original process() acquires world.mutex AFTER this inserted branch.
# Lock only the status branch; its scope ends before normal dispatch.
edit(server,'std::string process(unsigned& id, const std::string& line) {',
    '''std::string process(unsigned& id, const std::string& line) {
    {
        std::istringstream probe(line);std::string verb,protocol,extra;
        if(probe>>verb&&verb=="SERVERINFO"){
            if(!(probe>>protocol)||protocol!="1"||(probe>>extra))return "ERR serverinfo";
            std::lock_guard<std::mutex> status_lock(world.mutex);
            const auto h=world.players.find(world.host);
            const auto* actor=world.actor_registry.current(world.host);
            const bool live=h!=world.players.end()&&actor&&actor->map==h->second.level&&!h->second.level.empty();
            cst_browser::Info info;
            info.build=cst_browser::version;
            info.campaign=world.campaign.enabled()?world.campaign.meta().campaign:"-";
            info.host=world.campaign.enabled()?world.campaign.meta().owner:
                (h!=world.players.end()?h->second.name:"-");
            if(!cst_catalog::name_ok(info.host))info.host="-";
            info.map=live?h->second.level:"-";
            if(!cst_catalog::name_ok(info.map)||info.map=="-")info.map="-";
            info.phase=cst_catalog::phase_name(cst_catalog::phase(world.host,info.map!="-"));
            info.players=static_cast<unsigned>(world.players.size());
            info.slots=world.campaign.enabled()?world.campaign.meta().slots:cst_catalog::max_online;
            info.checkpoint=world.checkpoint.published.empty()?0:world.checkpoint.revision;
            info.disk=world.disk.fault?"fault":"ok";
            return cst_browser::encode(info);
        }
    }''')
gui=Path("src/cst_coop_menu.cpp")
edit(gui,'#include <windows.h>','#include <winsock2.h>\n#include <ws2tcpip.h>\n#include <windows.h>')
edit(gui,'#include "cst_persistent_world.hpp"','#include "cst_persistent_world.hpp"\n#include "cst_browser_win.hpp"\n#include <future>\n#include <algorithm>\n#include <stdexcept>')
edit(gui,'START, STATUS, REFRESH };','START, STATUS, REFRESH, BROWSER_LIST, BROWSER_ADD, BROWSER_REMOVE, BROWSER_REFRESH };')
edit(gui,'void launch(){','#include "cst_browser_menu.inc"\nvoid launch(){')
edit(gui,'    if(m==Mode::Create&&fs::exists','    if(m==Mode::Join&&!browser_join_ok(ip))return;\n    if(m==Mode::Create&&fs::exists')
edit(gui,'    EnableWindow(start,!parent&&!worker&&!server&&pending_worker.empty());',
    '    browser_tick();\n    EnableWindow(start,!parent&&!worker&&!server&&pending_worker.empty());')
edit(gui,'            refresh();if(parent)message(',
    '''            browser_list=control(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|WS_TABSTOP|LBS_NOTIFY|WS_HSCROLL,20,425,525,110,BROWSER_LIST);
            control(L"BUTTON",L"\\u0414\\u043e\\u0431\\u0430\\u0432\\u0438\\u0442\\u044c IP",WS_TABSTOP,20,542,165,32,BROWSER_ADD);
            control(L"BUTTON",L"\\u0423\\u0434\\u0430\\u043b\\u0438\\u0442\\u044c",WS_TABSTOP,200,542,165,32,BROWSER_REMOVE);
            control(L"BUTTON",L"\\u041e\\u0431\\u043d\\u043e\\u0432\\u0438\\u0442\\u044c \\u0441\\u0435\\u0440\\u0432\\u0435\\u0440\\u044b",WS_TABSTOP,380,542,165,32,BROWSER_REFRESH);
            browser_load();browser_refresh();
            refresh();if(parent)message(''')
edit(gui,'            if(LOWORD(wp)==MODE&&HIWORD(wp)==CBN_SELCHANGE)refresh();',
    '''            if(LOWORD(wp)==BROWSER_ADD)browser_add();
            else if(LOWORD(wp)==BROWSER_REMOVE)browser_remove();
            else if(LOWORD(wp)==BROWSER_REFRESH)browser_refresh();
            else if(LOWORD(wp)==BROWSER_LIST&&HIWORD(wp)==LBN_SELCHANGE)browser_select();
            else if(LOWORD(wp)==MODE&&HIWORD(wp)==CBN_SELCHANGE){browser_selected.clear();refresh();}''')
edit(gui,'590,465,nullptr','590,635,nullptr')
edit(gui,'0.38.0','0.39.0',2)
edit("CMakeLists.txt","target_link_libraries(cst_coop_menu PRIVATE user32 gdi32 shell32)",
    "target_link_libraries(cst_coop_menu PRIVATE user32 gdi32 shell32 ws2_32)")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_server_browser_test tests/server_browser_test.cpp)\nadd_test(NAME server_browser COMMAND cst_server_browser_test)\n")
edit(hook,'row("CLEAR SKY TOGETHER 0.38.0",','row("CLEAR SKY TOGETHER 0.39.0",')
edit(hook,"[CST 0.38.0] frame hook active:","[CST 0.39.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.38.0","0.39.0")
old=Path("ci-runtime/CST_0.38.0_README.txt")
new=old.with_name("CST_0.39.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.38.0 - Cooperative Menu","0.39.0 - Server Browser",1)+"""

Server Browser: read-only SERVERINFO 1 before JOIN, saved explicit
IPv4 endpoints and loopback, asynchronous refresh, campaign, host map,
connected slots, version, checkpoint revision and query latency.
Select a compatible non-full server to fill Join by IP. Refresh if
the observation is stale. Manual direct IP remains separate.
No automatic LAN broadcast, public master server or authentication.
See SERVER_BROWSER_039.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.38.0","0.39.0")+
    "\n0.39.0: список доверенных адресов, проверка версии, доступности, кампании и числа игроков. "
    "Автопоиск LAN и публичный список пока отсутствуют.\n",encoding="utf-8")
copyfile("ci/SERVER_BROWSER_039.md","ci-runtime/SERVER_BROWSER_039.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.39.0 Server Browser overlay applied")
