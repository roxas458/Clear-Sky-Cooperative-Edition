"""CST 0.64.8: world persistence."""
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
# Keep durable observations separate from live game authority.
copyfile("ci/cst_world_archive.hpp","src/cst_world_archive.hpp")
copyfile("ci/world_archive_test.cpp","tests/world_archive_test.cpp")
edit(server,'#include "cst_unified_alife.hpp"','#include "cst_unified_alife.hpp"\n#include "cst_world_archive.hpp"')
edit(server,'    cst_unified::DynamicStore dynamic_world;',
    '    cst_unified::DynamicStore dynamic_world;\n    cst_world_archive::Archive<cst_persist::Disk> world_archive;')
edit(server,'                world.character_profiles.attach(world.disk,world.campaign);',
    '                world.character_profiles.attach(world.disk,world.campaign);\n                world.world_archive.attach(world.disk,campaign_id,designated_host);')
edit(server,'    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){',
    '''    if(op=="WORLDARCHIVE"){
        std::string action,raw;uint64_t revision=0;
        if(!(in>>action))return "ERR archive_arguments";
        const auto now=cst_world_archive::Clock::now();
        const auto& save=world.checkpoint;
        if(action=="STATUS"&&end(in))return world.world_archive.status(save.revision,save.published);
        if(action=="COMPARE"&&end(in))return world.world_archive.compare(save.revision,save.published,world.host,world.zone,world.dynamic_world,now);
        if(action=="CAPTURE"&&(in>>raw)&&end(in)&&cst_authority::number(raw,revision))
            return world.world_archive.capture(id,world.host,revision,save.revision,save.published,
                world.players.at(id).level,world.zone,world.dynamic_world,now);
        return "ERR archive_arguments";
    }
    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_world_archive_test tests/world_archive_test.cpp)\nadd_test(NAME world_archive COMMAND cst_world_archive_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.7"','version="0.64.8"')
edit("src/cst_coop_menu.cpp","0.64.7","0.64.8",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.7",','row("CLEAR SKY TOGETHER 0.64.8",')
edit(hook,"[CST 0.64.7] frame hook active:","[CST 0.64.8] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.7","0.64.8")
old=Path("ci-runtime/CST_0.64.7_README.txt")
new=old.with_name("CST_0.64.8_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.7 - Shared Objects","0.64.8 - World Persistence",1)+"""

World Persistence: durable checkpoint-bound host observations, restart
recovery and comparison against fresh world feeds. Historical telemetry
never becomes native live authority. See WORLD_PERSISTENCE_0648.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.7","0.64.8")+
    "\n0.64.8: архив наблюдаемого мира с привязкой к контрольному сохранению, восстановление архива и сверка свежих данных.\n",encoding="utf-8")
copyfile("ci/WORLD_PERSISTENCE_0648.md","ci-runtime/WORLD_PERSISTENCE_0648.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.8 World Persistence overlay applied")
