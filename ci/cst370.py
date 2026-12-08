"""CST 0.37.0: shared checkpoint-bound participant metadata and recovery history."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
copyfile("ci/cst_shared_saves.hpp","src/cst_shared_saves.hpp")
edit(server,'#include "cst_campaign_progress.hpp"','#include "cst_campaign_progress.hpp"\n#include "cst_shared_saves.hpp"')
edit(server,'    cst_progress::Progress<cst_persist::Disk> progress;',
    '    cst_progress::Progress<cst_persist::Disk> progress;\n    cst_shared_saves::Store<cst_persist::Disk> shared_saves;')
edit(server,'            if(named_campaign)world.progress.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);',
    '''            if(named_campaign){
                world.progress.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);
                world.shared_saves.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);
            }''')
edit(server,'    if(op=="CAMPAIGNANCHOR"){',
    '''    if(op=="SHAREDSAVE"){
        uint64_t story_rev=0,save_rev=0;
        if(!(in>>story_rev>>save_rev)||!end(in))return "ERR shared_save_arguments";
        return world.shared_saves.capture(id,world.host,story_rev,save_rev,world.players,world.campaign,
            world.story,world.actor_registry,world.progress,world.checkpoint.revision,world.checkpoint.published);
    }
    if(op=="SHAREDSAVESTATUS" && end(in))
        return world.shared_saves.status(world.campaign.player(id),world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="SHAREDPLAYER" && end(in))
        return world.shared_saves.own(world.campaign.player(id),world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="SHAREDSAVEHISTORY" && end(in))
        return world.shared_saves.list(world.campaign.player(id));
    if(op=="CAMPAIGNANCHOR"){''')
edit(bridge,'        if(op=="CAMPAIGNANCHOR"){','        if(op=="CAMPAIGNANCHOR"||op=="SHAREDSAVE"){')
edit(bridge,'        }else if(op=="CAMPAIGNRECOVERY"){',
    '        }else if(op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){')
edit(hook,'        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){',
    '''        if(cmd=="shared status"||cmd=="shared player"||cmd=="shared history"||cmd.rfind("shared save ",0)==0){
            if(!world_role||!world_role()||!story_mark||!story_view.host){
                Msg("[CST shared saves] No current session journal");return;
            }
            std::string request;
            if(cmd=="shared status")request="SHAREDSAVESTATUS";
            else if(cmd=="shared player")request="SHAREDPLAYER";
            else if(cmd=="shared history")request="SHAREDSAVEHISTORY";
            else {
                if(world_role()!=2){Msg("[CST shared saves] Host only");return;}
                std::istringstream in(cmd.substr(12));uint64_t rev=0;
                if(!(in>>rev)||!rev||!cst_story::end(in)){
                    Msg("[CST shared saves] Usage: cst_story shared save <revision>");return;
                }
                request="SHAREDSAVE "+std::to_string(story_view.revision)+" "+std::to_string(rev);
            }
            Msg(story_mark(request.c_str())?"[CST shared saves] Request queued":"[CST shared saves] Request pending or disconnected");
            return;
        }
        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){''')
edit(hook,'anchor <revision> | recovery | help. No automatic quest completion.',
    'anchor <revision> | recovery | shared save <revision> | shared status | shared player | shared history | help. No automatic quest completion.')

edit(hook,'row("CLEAR SKY TOGETHER 0.36.0",','row("CLEAR SKY TOGETHER 0.37.0",')
edit(hook,"[CST 0.36.0] frame hook active:","[CST 0.37.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.36.0","0.37.0")
copyfile("ci/shared_saves_test.cpp","tests/shared_saves_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_saves_test tests/shared_saves_test.cpp)\nadd_test(NAME shared_saves COMMAND cst_shared_saves_test)\n")
old=Path("ci-runtime/CST_0.36.0_README.txt")
new=old.with_name("CST_0.37.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.36.0 - Cooperative Campaign","0.37.0 - Shared Saves",1)+"""

Shared Saves: immutable, checkpoint-bound group metadata (up to three
revisions), atomically committed in shared_saves.cst. Requires named
campaign, a bound story anchor, fresh native actor observations and
matching complete journals for every connected participant. Retains
each participant's observed map, position, yaw, faction, outfit code
and alive flag; not inventory, health, or a native character save.
cst_story shared save <revision> (host), shared status, shared player,
shared history. Old metadata is not applied to the engine. A checkpoint
and its reference/metadata are separate commits; stale data is reported
rather than merged. See SHARED_SAVES_037.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.36.0","0.37.0")+
    "\n0.37.0: отдельные метаданные участников общей контрольной точки, атомарная запись группы, "
    "история трёх ревизий, проверка после переподключения. Без автоматического восстановления CActor.\n",encoding="utf-8")
copyfile("ci/SHARED_SAVES_037.md","ci-runtime/SHARED_SAVES_037.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.37.0 Shared Saves overlay applied")
