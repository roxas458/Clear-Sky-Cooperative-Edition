"""CST 0.47.0: durable individual character observation profiles."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_character_profiles.hpp","src/cst_character_profiles.hpp")
edit(server,'#include "cst_shared_saves.hpp"','#include "cst_shared_saves.hpp"\n#include "cst_character_profiles.hpp"')
edit(server,'    cst_revision::Campaign campaign_revision;','    cst_revision::Campaign campaign_revision;\n    cst_character::Store<cst_persist::Disk> character_profiles;')
edit(server,'                world.shared_saves.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);',
    '                world.shared_saves.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);\n                world.character_profiles.attach(world.disk,world.campaign);')
s=server.read_text(encoding="utf-8")
old="world.coop.remove(id),world.authority.remove(id);"
if not s.count(old):raise RuntimeError("Missing character observation lifecycle anchor")
server.write_text(s.replace(old,"world.coop.remove(id),world.authority.remove(id),world.character_profiles.remove(id);"),encoding="utf-8")
edit(server,'''        if(op=="COOPUPDATE")
            return world.authority.apply(world.coop,id,world.host,line,world.players.at(id).level);''',
    '''        if(op=="COOPUPDATE"){
            auto reply=world.authority.apply(world.coop,id,world.host,line,world.players.at(id).level);
            if(reply.rfind("COOP ",0)==0)world.character_profiles.observe(id,world.actor_registry);
            return reply;
        }''')
edit(server,'        return world.authority.apply(world.coop,id,world.host,update,world.players.at(id).level);',
    '''        auto reply=world.authority.apply(world.coop,id,world.host,update,world.players.at(id).level);
        if(reply.rfind("COOP ",0)==0)world.character_profiles.observe(id,world.actor_registry);
        return reply;''')
edit(server,'    if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNTASKS"||op=="CAMPAIGNACK"){',
    '''    if(op=="CHARSTATUS"||op=="CHARREAD"||op=="CHARSAVE"){
        const auto slot=world.campaign.player(id);
        const uint64_t checkpoint=world.checkpoint.published.empty()?0:world.checkpoint.revision;
        if(op=="CHARSTATUS"||op=="CHARREAD"){
            if(!end(in))return "ERR character_arguments";
            return op=="CHARSTATUS"?world.character_profiles.status(slot,checkpoint):world.character_profiles.read(slot);
        }
        std::string value;uint64_t expected=0;
        if(!(in>>value)||!end(in)||!cst_authority::number(value,expected))return "ERR character_arguments";
        return world.character_profiles.capture(id,slot,expected,checkpoint,world.players,world.actor_registry,world.coop);
    }
    if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNTASKS"||op=="CAMPAIGNACK"){''')
bridge=Path("src/bridge.cpp")
edit(bridge,'        }else if(op=="CAMPAIGNACK"){',
    '''        }else if(op=="CHARSAVE"){
            std::string revision;
            if(!(in>>revision)||revision.empty()||revision.size()>20||
               revision.find_first_not_of("0123456789")!=std::string::npos||!cst_story::end(in))return 0;
        }else if(op=="CAMPAIGNACK"){''')
edit(bridge,'        }else if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){',
    '        }else if(op=="CHARSTATUS"||op=="CAMPAIGNSYNC"||op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){')
edit(hook,'        if(cmd=="sync"||cmd.rfind("ack ",0)==0){',
    '''        if(cmd=="character status"||cmd.rfind("character save ",0)==0){
            if(!world_role||!world_role()||!story_mark){
                Msg("[CST character] No current session");return;
            }
            const auto request=cmd=="character status"?std::string("CHARSTATUS"):"CHARSAVE "+cmd.substr(15);
            Msg(story_mark(request.c_str())?"[CST character] Request queued":"[CST character] Invalid request, pending or disconnected");
            return;
        }
        if(cmd=="sync"||cmd.rfind("ack ",0)==0){''')
edit(hook,'sync | ack <epoch> <revision> | help. No automatic quest completion.',
    'sync | ack <epoch> <revision> | character status | character save <revision> | help. No automatic quest completion.')
copyfile("ci/character_profiles_test.cpp","tests/character_profiles_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_character_profiles_test tests/character_profiles_test.cpp)\nadd_test(NAME character_profiles COMMAND cst_character_profiles_test)\n")
edit("src/cst_server_browser.hpp",'version="0.46.0"','version="0.47.0"')
edit("src/cst_coop_menu.cpp","0.46.0","0.47.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.46.0",','row("CLEAR SKY TOGETHER 0.47.0",')
edit(hook,"[CST 0.46.0] frame hook active:","[CST 0.47.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.46.0","0.47.0")
old=Path("ci-runtime/CST_0.46.0_README.txt")
new=old.with_name("CST_0.47.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.46.0 - Campaign Synchronization","0.47.0 - Character Persistence",1)+"""

Character Persistence: individual durable observed profiles by campaign slot,
revision checked explicit capture, fresh native binding and complete
inventory summary. cst_story character status / character save <revision>.
No automatic actor restore, native inventory grants or item-instance persistence.
See CHARACTER_PERSISTENCE_047.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.46.0","0.47.0")+
    "\n0.47.0: индивидуальные наблюдаемые профили, ревизии, снимок денег, характеристик и состава инвентаря.\n",encoding="utf-8")
copyfile("ci/CHARACTER_PERSISTENCE_047.md","ci-runtime/CHARACTER_PERSISTENCE_047.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.47.0 Character Persistence overlay applied")
