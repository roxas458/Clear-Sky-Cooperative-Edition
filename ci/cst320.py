"""CST 0.32.0: independent persistent campaign catalog and transport identity boundary."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_campaign_catalog.hpp","src/cst_campaign_catalog.hpp")

edit(server,'#include "cst_save_history.hpp"','#include "cst_save_history.hpp"\n#include "cst_campaign_catalog.hpp"')
edit(server,'    cst_persist::Disk disk;',
    '    cst_persist::Disk disk;\n    cst_catalog::Campaign<cst_persist::Disk> campaign;')
# New campaign mode is opt-in. The old ephemeral and --persistent modes
# keep their exact paths and wire behavior. No migration of old saves.
edit(server,'''if(argc>5||(argc==5&&std::string(argv[4])!="--persistent"))
            throw std::runtime_error("Usage: cst_server [IP] [PORT] [FIXED_HOST_NAME] [--persistent]");''',
    '''const bool legacy_persistent=argc==5&&std::string(argv[4])=="--persistent";
        const bool named_campaign=(argc==6||argc==7)&&std::string(argv[4])=="--campaign";
        if(argc>4&&!legacy_persistent&&!named_campaign)
            throw std::runtime_error("Usage: cst_server [IP] [PORT] [FIXED_HOST_NAME] [--persistent | --campaign ID [SLOTS]]");
        const std::string campaign_id=named_campaign?argv[5]:"";
        unsigned campaign_slots=cst_catalog::max_online;
        if(named_campaign&&(!cst_catalog::campaign_ok(campaign_id)||
            (argc==7&&!cst_catalog::slot_count(argv[6],campaign_slots))))
            throw std::runtime_error("Campaign ID: lowercase letters, digits, _ or -; slots 1-4");''')
edit(server,'''        if(argc==5){
            // Names have already passed the fixed-host token validation.
            // Prefix avoids Windows reserved device names, e.g. CON or NUL.
            const auto directory=std::filesystem::path("cst_persistent")/("host_"+designated_host);''',
    '''        if(legacy_persistent||named_campaign){
            if(named_campaign&&!cst_catalog::name_ok(designated_host))
                throw std::runtime_error("Named campaign requires a fixed host");
            const auto directory=named_campaign?
                std::filesystem::path("cst_campaigns")/("campaign_"+campaign_id):
                std::filesystem::path("cst_persistent")/("host_"+designated_host);''')
edit(server,'            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);',
    '''            if(named_campaign)world.campaign.attach(world.disk,campaign_id,designated_host,campaign_slots);
            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);''')
edit(server,'''        if(world.disk.enabled)std::cout<<"Persistent session: cst_persistent/host_"<<designated_host''',
    '''        if(world.campaign.enabled())std::cout<<"Named campaign: "<<campaign_id
            <<" | slots="<<campaign_slots<<" | authority=host_relay"<<std::endl;
        else if(world.disk.enabled)std::cout<<"Persistent session: cst_persistent/host_"<<designated_host''')
# The join path holds world.mutex and has already checked protocol tokens
# and the existing global online cap. A failed disk write must not admit.
edit(server,'id=world.next++; world.players.emplace(id,Player{name}); world.inventory.join(id);',
    '''if(world.campaign.enabled()){
            if(!world.host&&name!=designated_host&&world.players.size()+1>=world.campaign.meta().slots)
                return "ERR campaign_host_reserved";
            const auto result=world.campaign.join(world.next,name);
            if(!result.empty())return result;
        }
        id=world.next++; world.players.emplace(id,Player{name}); world.inventory.join(id);''')
edit(server,'world.players.erase(id);','world.campaign.leave(id); world.players.erase(id);')
edit(server,'    if(op=="PERSIST" && end(in)){',
    '''    if(op=="CAMPAIGNINFO" && end(in)){
        const auto host=world.players.find(world.host);
        return world.campaign.info(world.host,host!=world.players.end()&&!host->second.level.empty(),
            world.checkpoint.published.empty()?0:world.checkpoint.revision);
    }
    if(op=="CAMPAIGNPLAYER" && end(in)){
        const auto slot=world.campaign.player(id);
        return slot?"CAMPAIGNPLAYER 1 "+std::to_string(slot):"ERR no_campaign";
    }
    if(op=="CAMPAIGNROSTER" && end(in))return world.campaign.roster();
    if(op=="PERSIST" && end(in)){''')

edit(hook,'row("CLEAR SKY TOGETHER 0.31.0",','row("CLEAR SKY TOGETHER 0.32.0",')
edit(hook,"[CST 0.31.0] frame hook active:","[CST 0.32.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.31.0","0.32.0")
copyfile("ci/campaign_catalog_test.cpp","tests/campaign_catalog_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_catalog_test tests/campaign_catalog_test.cpp)\nadd_test(NAME campaign_catalog COMMAND cst_campaign_catalog_test)\n")
old=Path("ci-runtime/CST_0.31.0_README.txt")
new=old.with_name("CST_0.32.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.31.0 - Shared World Foundation","0.32.0 - Architecture Overhaul",1)+"""

Architecture Overhaul: optional named campaigns, independent of the host
directory name, durable stable participant slots and a transport/session
boundary. CLI: cst_server.exe 127.0.0.1 27040 Host --campaign story_01 4
Original temporary and --persistent modes remain available. Named
campaigns use cst_campaigns/campaign_<id>, including the existing
checksummed checkpoint and stash infrastructure, with a separate
campaign.cst catalog. A persistent name slot is not authentication
and does not save individual characters. The active cap remains 4.
CAMPAIGNINFO / CAMPAIGNPLAYER / CAMPAIGNROSTER are raw server protocol
commands for diagnostics and a future cooperative UI; not game console
commands. The authority is still the host's engine, not a headless world.
No automatic campaign migration or public server support.
See ARCHITECTURE_032.md. Windows builds are manual only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.31.0","0.32.0")+
    "\n0.32.0: именованные кампании, постоянные слоты участников, отдельное хранилище. "
    "Лимит 4; симуляция пока на хосте. Сборка только вручную.\n",encoding="utf-8")
copyfile("ci/ARCHITECTURE_032.md","ci-runtime/ARCHITECTURE_032.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.32.0 Architecture Overhaul overlay applied")
