"""CST 0.64.5: shared squads."""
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
# Reuse the A catalogue rather than allocating a second identity space.
edit(server,'    if(op=="ALIFESHARED"||op=="ALIFEPAGE"){',
    '''    if(op=="FACTIONINFO"||op=="FACTIONSTABLE"||op=="FACTIONEVENTS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="FACTIONINFO")return end(in)?registry.faction_info():"ERR faction_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c)||!cst_authority::number(a,epoch))return "ERR faction_page";
        if(op=="FACTIONEVENTS"){
            if(!end(in)||!cst_authority::number(b,offset)||!cst_authority::number(c,count)||
               !count||count>32)return "ERR faction_page";
            return registry.faction_history(epoch,offset,static_cast<unsigned>(count));
        }
        if(!(in>>d)||!end(in)||!cst_authority::number(b,revision)||!cst_authority::number(c,offset)||
           !cst_authority::number(d,count)||offset>cst_zone::row_limit||!count||count>32)
            return "ERR faction_page";
        return registry.faction_stable_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="TERRITORYINFO"||op=="TERRITORYPAGE"||op=="TERRITORYEVENTS"||op=="TERRITORYSAMPLE"||op=="FACTIONPAGE"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="TERRITORYINFO")return end(in)?registry.territory_info():"ERR territory_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c)||!cst_authority::number(a,epoch))return "ERR territory_page";
        if(op=="TERRITORYEVENTS"){
            if(!end(in)||!cst_authority::number(b,offset)||!cst_authority::number(c,count)||
               !count||count>32)return "ERR territory_page";
            return registry.territory_history(epoch,offset,static_cast<unsigned>(count));
        }
        if(!(in>>d)||!end(in)||!cst_authority::number(b,revision)||!cst_authority::number(c,offset)||
           !cst_authority::number(d,count)||offset>cst_zone::row_limit||!count||count>32)return "ERR territory_page";
        if(op=="FACTIONPAGE")return registry.faction_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        if(op=="TERRITORYSAMPLE")return registry.territory_sample(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        return registry.territory_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="SQUADINFO"||op=="SQUADPAGE"||op=="SQUADMEMBERS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="SQUADINFO")return end(in)?registry.squad_info():"ERR squad_arguments";
        std::string a,b,c,d,group;uint64_t epoch=0,revision=0,offset=0,count=0,id=0;
        if(!(in>>a>>b)||!cst_authority::number(a,epoch)||!cst_authority::number(b,revision))
            return "ERR squad_page";
        if(op=="SQUADMEMBERS"){
            if(!(in>>group)||group.size()<2||group[0]!='A'||!cst_authority::number(group.substr(1),id)||!id)
                return "ERR squad_page";
        }
        if(!(in>>c>>d)||!end(in)||!cst_authority::number(c,offset)||!cst_authority::number(d,count)||
           offset>cst_zone::row_limit||!count||count>32)return "ERR squad_page";
        if(op=="SQUADMEMBERS")return registry.squad_members(epoch,revision,id,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        return registry.squad_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="ALIFESHARED"||op=="ALIFEPAGE"){''')
# Existing zone transport already delivers the accepted whole-graph census
# to the client. Display declared population without claiming full membership.
edit(hook,'        zone_hud+=" | shared A-Life "+std::to_string(online)+" online";',
    '''        zone_hud+=" | shared A-Life "+std::to_string(online)+" online";
        unsigned sampled_groups=0;
        uint64_t declared_members=0;
        for(const auto& r:snapshot.census.rows)if(r.kind=="squad"){++sampled_groups;declared_members+=r.members;}
        zone_hud+=" | roster "+std::to_string(sampled_groups)+" groups / "+std::to_string(declared_members)+" declared";''')
copyfile("ci/shared_squads_test.cpp","tests/shared_squads_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_squads_test tests/shared_squads_test.cpp)\nadd_test(NAME shared_squads COMMAND cst_shared_squads_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.4"','version="0.64.5"')
edit("src/cst_coop_menu.cpp","0.64.4","0.64.5",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.4",','row("CLEAR SKY TOGETHER 0.64.5",')
edit(hook,"[CST 0.64.4] frame hook active:","[CST 0.64.5] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.4","0.64.5")
old=Path("ci-runtime/CST_0.64.4_README.txt")
new=old.with_name("CST_0.64.5_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.4 - Shared Combat","0.64.5 - Shared Squads",1)+"""

Shared Squads: revision-checked roster and observed member views over
the existing A-Life catalogue, with explicit partial and ambiguous states.
No native squad assignment or shared AI control. See SHARED_SQUADS_0645.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.4","0.64.5")+
    "\n0.64.5: единый наблюдаемый реестр отрядов и участников, проверка согласованности состава и переходов.\n",encoding="utf-8")
copyfile("ci/SHARED_SQUADS_0645.md","ci-runtime/SHARED_SQUADS_0645.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.5 Shared Squads overlay applied")
