"""CST 0.64.0: shared A-Life."""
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
# Existing A-Life catalogue owns the IDs, with continuity across map unload.
edit(server,'    if(op=="NPCINFO"||op=="NPCPAGE"||op=="NPCEVENTS"){',
    '''    if(op=="ALIFESHARED"||op=="ALIFEPAGE"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="ALIFESHARED")return end(in)?registry.shared_info():"ERR alife_query";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c>>d)||!end(in)||!cst_authority::number(a,epoch)||
           !cst_authority::number(b,revision)||!cst_authority::number(c,offset)||
           !cst_authority::number(d,count)||offset>cst_zone::row_limit||
           !count||count>cst_unified::npc_page_limit)return "ERR alife_page";
        return registry.shared_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="NPCINFO"||op=="NPCPAGE"||op=="NPCEVENTS"){''')
# Guest native position correction is now on by default, still switchable.
edit(header,'    bool m_cst_native_npc=false;','    bool m_cst_native_npc=true;')
# The existing ZONEREAD view already carries the same host census into the game.
edit(hook,'        if(!snapshot.census.areas_complete)zone_hud+=" partial";',
    '''        if(!snapshot.census.areas_complete)zone_hud+=" partial";
        zone_hud+=" | shared A-Life "+std::to_string(online)+" online";
        if(!snapshot.census.complete)zone_hud+=" (sampled)";''')
copyfile("ci/shared_alife_test.cpp","tests/shared_alife_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_alife_test tests/shared_alife_test.cpp)\nadd_test(NAME shared_alife COMMAND cst_shared_alife_test)\n")
edit("src/cst_server_browser.hpp",'version="0.62.0"','version="0.64.0"')
edit("src/cst_coop_menu.cpp","0.62.0","0.64.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.62.0",','row("CLEAR SKY TOGETHER 0.64.0",')
edit(hook,"[CST 0.62.0] frame hook active:","[CST 0.64.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.62.0","0.64.0")
old=Path("ci-runtime/CST_0.62.0_README.txt")
new=old.with_name("CST_0.64.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.63.0 - Native NPC Integration","0.64.0 - Shared A-Life",1)+"""

Shared A-Life: cross-map observational continuity of the A catalogue,
online/offline population and squad/site links, suspended/stale state guards.
Native guest NPC position correction defaults ON in the native Join menu.
No shared spawn or centralized simulation. See SHARED_ALIFE_064.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.62.0","0.64.0")+
    "\n0.64.0: единый наблюдаемый реестр A-Life между локациями, отряды и статусы онлайн/офлайн. Native NPC Sync по умолчанию включён в меню подключения.\n",encoding="utf-8")
copyfile("ci/SHARED_ALIFE_064.md","ci-runtime/SHARED_ALIFE_064.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.0 Shared A-Life overlay applied")
