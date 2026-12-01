"""CST 0.40.0: large-scale multiplayer measurement and capacity gates."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_scale_metrics.hpp","src/cst_scale_metrics.hpp")
copyfile("ci/scale_metrics_test.cpp","tests/scale_metrics_test.cpp")
edit(server,'#include "cst_server_browser.hpp"','#include "cst_server_browser.hpp"\n#include "cst_scale_metrics.hpp"\nstatic cst_scale::Metrics cst_transport_metrics;')
edit(server,'    Socket sock(fd); low_latency(fd); unsigned id=0;',
    '    Socket sock(fd); low_latency(fd); unsigned id=0;\n    cst_scale::Connection measured_connection(cst_transport_metrics);')
edit(server,'        while(reader.read(fd,line,cst::wire_capacity)){\n            std::string reply;',
    '        while(reader.read(fd,line,cst::wire_capacity)){\n            const auto request_started=cst_scale::Clock::now();\n            std::string reply;')
edit(server,'            if(!send_line(fd,reply))break;',
    '''            const auto processing=std::chrono::duration_cast<std::chrono::microseconds>(
                cst_scale::Clock::now()-request_started).count();
            cst_transport_metrics.request(line.size(),reply,static_cast<uint64_t>(processing));
            const bool delivered=send_line(fd,reply);
            cst_transport_metrics.transmit(reply.size(),delivered);
            if(!delivered)break;''')
# Keep load counters separate from player identity, save data and gameplay.
# This diagnostic is read-only and available to joined participants only.
edit(server,'    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();',
    '''    if(op=="LOADINFO"){
        unsigned schema=0;if(!id||!(in>>schema)||schema!=1||!end(in))return "ERR loadinfo";
        return cst_transport_metrics.read(static_cast<unsigned>(world.players.size()),
            world.campaign.enabled()?world.campaign.meta().slots:cst_catalog::max_online);
    }
    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();''')
# Correct the RTT classification: the active native pose verb was added in 0.34.
edit("src/bridge.cpp",'if(command=="STATE2"||command=="STATE3"||command.rfind("POSEPROFILE ",0)==0||',
    'if(command=="STATE2"||command=="STATE3"||command.rfind("POSEACTOR ",0)==0||command.rfind("POSEPROFILE ",0)==0||')
edit("src/cst_server_browser.hpp",'version="0.39.0"','version="0.40.0"')
edit("src/cst_coop_menu.cpp","0.39.0","0.40.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.39.0",','row("CLEAR SKY TOGETHER 0.40.0",')
edit(hook,"[CST 0.39.0] frame hook active:","[CST 0.40.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.39.0","0.40.0")
# Refuse silent expansion of only a subset of the four-player protocol.
for name,marker in {
    "src/cst_session.hpp":"player_limit=4",
    "src/cst_party.hpp":"max_players=4",
    "src/cst_actor_registry.hpp":"limit=4,",
    "src/cst_campaign_catalog.hpp":"max_online=4",
}.items():
    if marker not in Path(name).read_text(encoding="utf-8"):
        raise RuntimeError("Capacity audit changed: "+name)
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_scale_metrics_test tests/scale_metrics_test.cpp)\nadd_test(NAME scale_metrics COMMAND cst_scale_metrics_test)\n")
old=Path("ci-runtime/CST_0.39.0_README.txt")
new=old.with_name("CST_0.40.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.39.0 - Server Browser","0.40.0 - Large Scale Multiplayer",1)+"""

Large Scale Multiplayer: instrument real transport request processing,
application bytes, cache hits, active/peak socket handlers and errors.
LOADINFO 1 is a joined-only raw diagnostic. The native POSEACTOR RTT is
included in client net statistics. A bounded loopback benchmark exercises
four synthetic admitted peers and 0/4/8/16/32 status-only observers,
including rejection of a fifth join. It reports measured percentiles
only when executed. The four-player gameplay cap is unchanged; neither
32 players nor a dedicated world is implemented or certified.
See LARGE_SCALE_040.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.39.0","0.40.0")+
    "\n0.40.0: метрики нагрузки и локальный тест TCP; лимит игры остаётся 4. "
    "До 32 наблюдателей статуса, не игроков. Сборка вручную.\n",encoding="utf-8")
copyfile("ci/cst_scale_benchmark.py","ci-runtime/cst_scale_benchmark.py")
copyfile("ci/LARGE_SCALE_040.md","ci-runtime/LARGE_SCALE_040.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.40.0 Large Scale Multiplayer overlay applied")
