"""CST 0.36.0: persistent cooperative campaign reference and recovery workflow."""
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
copyfile("ci/cst_campaign_progress.hpp","src/cst_campaign_progress.hpp")
edit(server,'#include "cst_unified_alife.hpp"','#include "cst_unified_alife.hpp"\n#include "cst_campaign_progress.hpp"')
edit(server,'    cst_catalog::Campaign<cst_persist::Disk> campaign;',
    '    cst_catalog::Campaign<cst_persist::Disk> campaign;\n    cst_progress::Progress<cst_persist::Disk> progress;')
edit(server,'            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);',
    '''            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);
            if(named_campaign)world.progress.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);''')
edit(server,'    if(op=="CAMPAIGNINFO" && end(in)){',
    '''    if(op=="CAMPAIGNANCHOR"){
        uint64_t story_rev=0,save_rev=0;
        if(!(in>>story_rev>>save_rev)||!end(in))return "ERR anchor_arguments";
        const auto h=world.players.find(world.host);
        return world.progress.publish(id,world.host,story_rev,save_rev,world.story,
            world.checkpoint.revision,world.checkpoint.published,
            h==world.players.end()?std::string{}:h->second.level);
    }
    if(op=="CAMPAIGNBASE" && end(in))
        return world.progress.read(world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="CAMPAIGNRECOVERY" && end(in))
        return world.progress.recovery(id,world.host,world.players,world.story,
            world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="CAMPAIGNINFO" && end(in)){''')

# Reuse the existing serialized story-command channel and result handling.
# Do not expose a generic raw-command transport.
edit(bridge,'''        if(!(in>>op>>rev>>ready)||(op!="STORYREADY"&&op!="STORYFULLREADY")||ready>1||!cst_story::end(in))return 0;''',
    '''        if(!(in>>op))return 0;
        if(op=="CAMPAIGNANCHOR"){
            uint64_t checkpoint_rev=0;
            if(!(in>>rev>>checkpoint_rev)||!rev||!checkpoint_rev||!cst_story::end(in))return 0;
        }else if(op=="CAMPAIGNRECOVERY"){
            if(!cst_story::end(in))return 0;
        }else if(!(in>>rev>>ready)||(op!="STORYREADY"&&op!="STORYFULLREADY")||ready>1||!cst_story::end(in))return 0;''')
edit(hook,'        if(cmd=="ready"||cmd=="unready"){',
    '''        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){
            if(!world_role||!world_role()||!story_mark||!story_view.host){
                Msg("[CST story] No current session journal");return;
            }
            std::string request="CAMPAIGNRECOVERY";
            if(cmd!="recovery"){
                if(world_role()!=2){Msg("[CST story] Only the host can anchor a checkpoint");return;}
                std::istringstream in(cmd.substr(7));uint64_t rev=0;
                if(!(in>>rev)||!rev||!cst_story::end(in)){
                    Msg("[CST story] Usage: cst_story anchor <checkpoint_revision>");return;
                }
                request="CAMPAIGNANCHOR "+std::to_string(story_view.revision)+" "+std::to_string(rev);
            }
            Msg(story_mark(request.c_str())?"[CST story] Campaign request queued":"[CST story] Request pending or disconnected");
            return;
        }
        if(cmd=="ready"||cmd=="unready"){''')
edit(hook,'list | compare | follow on | follow off | ready | unready | help. No automatic quest completion.',
    'list | compare | follow on | follow off | ready | unready | anchor <revision> | recovery | help. No automatic quest completion.')

edit(hook,'row("CLEAR SKY TOGETHER 0.35.0",','row("CLEAR SKY TOGETHER 0.36.0",')
edit(hook,"[CST 0.35.0] frame hook active:","[CST 0.36.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.35.0","0.36.0")
copyfile("ci/campaign_progress_test.cpp","tests/campaign_progress_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_progress_test tests/campaign_progress_test.cpp)\nadd_test(NAME campaign_progress COMMAND cst_campaign_progress_test)\n")
old=Path("ci-runtime/CST_0.35.0_README.txt")
new=old.with_name("CST_0.36.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.35.0 - Unified A-Life","0.36.0 - Cooperative Campaign",1)+"""

Cooperative Campaign: named campaigns may store an explicit, immutable
observed host journal reference for the latest committed checkpoint.
The server verifies the checkpoint revision, the current story revision,
host authority, completeness and checksums; recovery compares each
player's journal to the live host and stored reference separately.
cst_story anchor <checkpoint_revision> (host), cst_story recovery.
Requires named campaign mode; ordinary launcher sessions are unchanged.
This is a host-attested reference, not proof of quest data inside a save.
No quest grants, script callbacks, rewards, forced travel or native save
merging. See COOPERATIVE_CAMPAIGN_036.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.35.0","0.36.0")+
    "\n0.36.0: сюжетный эталон именованной кампании, привязка к общему сейву, "
    "проверка восстановления и команды cst_story anchor/recovery. Сборка вручную.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_CAMPAIGN_036.md","ci-runtime/COOPERATIVE_CAMPAIGN_036.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.36.0 Cooperative Campaign overlay applied")
