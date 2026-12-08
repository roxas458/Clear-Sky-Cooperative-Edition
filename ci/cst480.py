"""CST 0.48.0: isolated scalable replication room."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_replication_lab.hpp","src/cst_replication_lab.hpp")
edit(server,'static cst_scale::Metrics cst_transport_metrics;',
    '''static cst_scale::Metrics cst_transport_metrics;
#include "cst_replication_lab.hpp"
static cst_lab::Room cst_replication_lab;
static bool cst_lab_enabled=false;''')
edit(server,'    cst_scale::Connection measured_connection(cst_transport_metrics);',
    '''    cst_scale::Connection measured_connection(cst_transport_metrics);
    cst_lab::Connection lab_connection(cst_replication_lab);''')
# No ordinary game, authentication or administration commands reach the
# normal world in lab mode. The same worker sends and measures the replies.
edit(server,'            if(id&&cst_access.denied(id)){',
    '''            if(cst_lab_enabled){
                reply=cst_replication_lab.request(lab_connection.id,line);
            }else if(id&&cst_access.denied(id)){''')
edit(server,'        const bool legacy_persistent=argc==5&&std::string(argv[4])=="--persistent";',
    '''        cst_lab_enabled=argc==6&&std::string(argv[4])=="--replication-lab";
        if(cst_lab_enabled){
            const auto slots=cst_lab::slots(argv[5]);
            if(std::string(argv[1])!="127.0.0.1"||!slots)
                throw std::runtime_error("Replication lab requires 127.0.0.1 and 8, 16 or 32 slots");
            cst_replication_lab.configure(slots);
        }
        const bool legacy_persistent=argc==5&&std::string(argv[4])=="--persistent";''')
edit(server,'if(argc>4&&!legacy_persistent&&!named_campaign)',
    'if(argc>4&&!legacy_persistent&&!named_campaign&&!cst_lab_enabled)')
edit(server,'[--persistent | --campaign ID [SLOTS]]','[--persistent | --campaign ID [SLOTS] | --replication-lab 8/16/32]')
edit(server,'        if(std::filesystem::exists(access_file)){',
    '''        if(cst_lab_enabled&&std::filesystem::exists(access_file))
            throw std::runtime_error("Use an isolated directory for the replication lab");
        if(std::filesystem::exists(access_file)){''')
# Default gameplay and persistent campaign caps are intentionally unchanged.
for name,marker in {
    "src/cst_session.hpp":"player_limit=4",
    "src/cst_party.hpp":"max_players=4",
    "src/cst_actor_registry.hpp":"limit=4,",
    "src/cst_campaign_catalog.hpp":"max_online=4",
}.items():
    if marker not in Path(name).read_text(encoding="utf-8"):
        raise RuntimeError("Legacy capacity boundary changed: "+name)
copyfile("ci/replication_lab_test.cpp","tests/replication_lab_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_replication_lab_test tests/replication_lab_test.cpp)\nadd_test(NAME replication_lab COMMAND cst_replication_lab_test)\n")
edit("src/cst_server_browser.hpp",'version="0.47.0"','version="0.48.0"')
edit("src/cst_coop_menu.cpp","0.47.0","0.48.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.47.0",','row("CLEAR SKY TOGETHER 0.48.0",')
edit(hook,"[CST 0.47.0] frame hook active:","[CST 0.48.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.47.0","0.48.0")
old=Path("ci-runtime/CST_0.47.0_README.txt")
new=old.with_name("CST_0.48.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.47.0 - Character Persistence","0.48.0 - Multiplayer Expansion",1)+"""

Multiplayer Expansion: isolated loopback replication room with 8/16/32
admitted synthetic peers, same-map distance-ranked bounded snapshots,
pose sequence validation, expiry and per-peer request budget.
The playable campaign cap remains four. No native engine integration
or larger-world validation. See MULTIPLAYER_EXPANSION_048.md.
Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.47.0","0.48.0")+
    "\n0.48.0: изолированный режим сетевой репликации на 8/16/32 синтетических участника, фильтрация по карте и расстоянию. Игровой лимит остаётся 4.\n",encoding="utf-8")
copyfile("ci/MULTIPLAYER_EXPANSION_048.md","ci-runtime/MULTIPLAYER_EXPANSION_048.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.48.0 Multiplayer Expansion overlay applied")
