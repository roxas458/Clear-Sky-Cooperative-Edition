"""CST 0.45.0: typed NPC lifecycle views on the existing A-Life catalogue."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
# The updated catalogue is copied by cst350.py; no second identity store.
edit(server,'    if(op=="UAINFO"||op=="UAPAGE"||op=="UAEVENTS"){',
    '''    if(op=="NPCINFO"||op=="NPCPAGE"||op=="NPCEVENTS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="NPCINFO")return end(in)?registry.npc_info():"ERR npc_query";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(op=="NPCPAGE"){
            if(!(in>>a>>b>>c>>d)||!end(in)||!cst_authority::number(a,epoch)||
               !cst_authority::number(b,revision)||!cst_authority::number(c,offset)||
               !cst_authority::number(d,count)||offset>cst_zone::row_limit||
               !count||count>cst_unified::npc_page_limit)return "ERR npc_page";
            return registry.npc_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        }
        if(!(in>>a>>b>>c)||!end(in)||!cst_authority::number(a,epoch)||
           !cst_authority::number(b,revision)||!cst_authority::number(c,count)||
           !count||count>cst_unified::npc_page_limit)return "ERR npc_page";
        return registry.npc_history(epoch,revision,static_cast<unsigned>(count));
    }
    if(op=="UAINFO"||op=="UAPAGE"||op=="UAEVENTS"){''')

copyfile("ci/npc_lifecycle_test.cpp","tests/npc_lifecycle_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_lifecycle_test tests/npc_lifecycle_test.cpp)\nadd_test(NAME npc_lifecycle COMMAND cst_npc_lifecycle_test)\n")
edit("src/cst_server_browser.hpp",'version="0.44.0"','version="0.45.0"')
edit("src/cst_coop_menu.cpp","0.44.0","0.45.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.44.0",','row("CLEAR SKY TOGETHER 0.45.0",')
edit(hook,"[CST 0.44.0] frame hook active:","[CST 0.45.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.44.0","0.45.0")
old=Path("ci-runtime/CST_0.44.0_README.txt")
new=old.with_name("CST_0.45.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.44.0 - World Authority","0.45.0 - NPC Lifecycle",1)+"""

NPC Lifecycle: read-only NPCINFO/NPCPAGE/NPCEVENTS over the A-Life catalogue,
same server IDs, explicit observation loss, death/life observations, map
and online/offline transitions, bounded event history and gap recovery.
No native spawn/despawn, persistent IDs or centralized AI.
See NPC_LIFECYCLE_045.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.44.0","0.45.0")+
    "\n0.45.0: журнал наблюдений NPC и мутантов, переходы Online/Offline, смена локаций, смерть, пропуски и неоднозначные идентификаторы.\n",encoding="utf-8")
copyfile("ci/NPC_LIFECYCLE_045.md","ci-runtime/NPC_LIFECYCLE_045.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.45.0 NPC Lifecycle overlay applied")
