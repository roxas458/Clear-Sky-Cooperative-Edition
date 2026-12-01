"""CST 0.35.0: unified server catalogue for observed A-Life and loaded objects."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_unified_alife.hpp","src/cst_unified_alife.hpp")
edit(server,'#include "cst_actor_registry.hpp"','#include "cst_actor_registry.hpp"\n#include "cst_unified_alife.hpp"')
edit(server,'    cst_zone::Store zone;','    cst_unified::ZoneStore zone;')
edit(server,'    cst_dynamic::Store dynamic_world;','    cst_unified::DynamicStore dynamic_world;')
# These are raw read-only queries after JOIN; never add them to the
# mutation protocol or allow a peer to select an arbitrary authority.
edit(server,'    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();',
    '''    if(op=="UAINFO"||op=="UAPAGE"||op=="UAEVENTS"){
        std::string feed;if(!(in>>feed)||(feed!="A"&&feed!="D"))return "ERR ua_feed";
        auto& registry=feed=="A"?world.zone.registry:world.dynamic_world.registry;
        registry.expire(world.host);
        if(op=="UAINFO"&&end(in))return registry.info();
        uint64_t epoch=0,revision=0;
        if(op=="UAPAGE"){
            unsigned offset=0,count=0;
            if(!(in>>epoch>>revision>>offset>>count)||!end(in))return "ERR ua_page";
            return registry.page(epoch,revision,offset,count);
        }
        if(op=="UAEVENTS"){
            uint64_t after=0;
            if(!(in>>epoch>>after)||!end(in))return "ERR ua_history";
            return registry.history(epoch,after);
        }
        return "ERR ua_query";
    }
    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();''')

edit(hook,'row("CLEAR SKY TOGETHER 0.34.0",','row("CLEAR SKY TOGETHER 0.35.0",')
edit(hook,"[CST 0.34.0] frame hook active:","[CST 0.35.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.34.0","0.35.0")
copyfile("ci/unified_alife_test.cpp","tests/unified_alife_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_unified_alife_test tests/unified_alife_test.cpp)\nadd_test(NAME unified_alife COMMAND cst_unified_alife_test)\n")
old=Path("ci-runtime/CST_0.34.0_README.txt")
new=old.with_name("CST_0.35.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.34.0 - Native Cooperative","0.35.0 - Unified A-Life",1)+"""

Unified A-Life: server-side observation catalogue with separate A-Life and
loaded-object streams, process-local entity IDs, bounded pages and event
history, freshness/epoch checks, ambiguous identity quarantine and
two-complete-scan disappearance confirmation. UAINFO, UAPAGE and UAEVENTS
are read-only raw protocol commands. Existing ZONEPUT/DYNPUT remain host
observations, not a standalone world simulation. No native NPC or item
allocation/deletion is enabled by this catalogue. See UNIFIED_ALIFE_035.md.
Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.34.0","0.35.0")+
    "\n0.35.0: серверный каталог наблюдаемых NPC, отрядов и объектов, страницы, события и защита от неполных снимков. "
    "Нативное создание/удаление на клиентах ещё не реализовано.\n",encoding="utf-8")
copyfile("ci/UNIFIED_ALIFE_035.md","ci-runtime/UNIFIED_ALIFE_035.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.35.0 Unified A-Life overlay applied")
