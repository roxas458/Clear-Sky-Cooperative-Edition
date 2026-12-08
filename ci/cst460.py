"""CST 0.46.0: canonical live campaign revision and peer acknowledgements."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_campaign_revision.hpp","src/cst_campaign_revision.hpp")
edit(server,'#include "cst_campaign_progress.hpp"','#include "cst_campaign_progress.hpp"\n#include "cst_campaign_revision.hpp"')
edit(server,'    cst_story::Store story;','    cst_story::Store story;\n    cst_revision::Campaign campaign_revision;')
s=server.read_text(encoding="utf-8")
for old,new in (
    ("world.story.remove(id);","world.story.remove(id),world.campaign_revision.remove(id);"),
    ("world.story.host_changed();","world.story.host_changed(),world.campaign_revision.reset();"),
):
    if not s.count(old):raise RuntimeError("Missing story lifecycle anchor: "+old)
    s=s.replace(old,new)
server.write_text(s,encoding="utf-8")
edit(server,'    if(op=="STORYSCAN") return world.story.submit(id,world.host,world.players.at(id).level,in);',
    '''    if(op=="STORYSCAN"){
        world.campaign_revision.refresh(world.story,world.host,world.players);
        auto reply=world.story.submit(id,world.host,world.players.at(id).level,in);
        if(reply=="OK STORYSCAN")world.campaign_revision.refresh(world.story,world.host,world.players);
        return reply;
    }
    if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNTASKS"||op=="CAMPAIGNACK"){
        world.campaign_revision.refresh(world.story,world.host,world.players);
        if(op=="CAMPAIGNSYNC"){
            if(!end(in))return "ERR campaign_sync_arguments";
            const bool saved=!world.checkpoint.published.empty();
            return world.campaign_revision.status(id,world.story,world.players,
                world.progress.status(world.checkpoint.revision,saved),saved?world.checkpoint.revision:0);
        }
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b)||!cst_authority::number(a,epoch)||!cst_authority::number(b,revision))
            return "ERR campaign_sync_arguments";
        if(op=="CAMPAIGNACK"){
            if(!end(in))return "ERR campaign_sync_arguments";
            return world.campaign_revision.ack(id,epoch,revision,world.story,world.players);
        }
        if(!(in>>c>>d)||!end(in)||!cst_authority::number(c,offset)||
            !cst_authority::number(d,count)||offset>cst_story::task_limit||!count||count>16)
            return "ERR campaign_sync_page";
        return world.campaign_revision.page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }''')
bridge=Path("src/bridge.cpp")
edit(bridge,'        }else if(op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){',
    '''        }else if(op=="CAMPAIGNACK"){
            std::string epoch,revision;
            if(!(in>>epoch>>revision)||epoch.empty()||revision.empty()||epoch.size()>20||revision.size()>20||
               epoch.find_first_not_of("0123456789")!=std::string::npos||
               revision.find_first_not_of("0123456789")!=std::string::npos||!cst_story::end(in))return 0;
        }else if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){''')
edit(hook,'        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){',
    '''        if(cmd=="sync"||cmd.rfind("ack ",0)==0){
            if(!world_role||!world_role()||!story_mark){
                Msg("[CST story] No current session journal");return;
            }
            const auto request=cmd=="sync"?std::string("CAMPAIGNSYNC"):"CAMPAIGNACK "+cmd.substr(4);
            Msg(story_mark(request.c_str())?"[CST story] Campaign sync request queued":"[CST story] Invalid request, pending or disconnected");
            return;
        }
        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){''')
edit(hook,'shared history | help. No automatic quest completion.',
    'shared history | sync | ack <epoch> <revision> | help. No automatic quest completion.')
copyfile("ci/campaign_revision_test.cpp","tests/campaign_revision_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_revision_test tests/campaign_revision_test.cpp)\nadd_test(NAME campaign_revision COMMAND cst_campaign_revision_test)\n")
edit("src/cst_server_browser.hpp",'version="0.45.0"','version="0.46.0"')
edit("src/cst_coop_menu.cpp","0.45.0","0.46.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.45.0",','row("CLEAR SKY TOGETHER 0.46.0",')
edit(hook,"[CST 0.45.0] frame hook active:","[CST 0.46.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.45.0","0.46.0")
old=Path("ci-runtime/CST_0.45.0_README.txt")
new=old.with_name("CST_0.46.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.45.0 - NPC Lifecycle","0.46.0 - Campaign Synchronization",1)+"""

Campaign Synchronization: canonical fresh host journal, epoch/revision,
bounded task pages, idempotent peer acknowledgements and anchor status.
cst_story sync / ack <epoch> <revision>. No forced quest or dialogue
execution, reward replay or native save merging.
See CAMPAIGN_SYNCHRONIZATION_046.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.45.0","0.46.0")+
    "\n0.46.0: единая ревизия сюжетного журнала, подтверждения участников, сверка заданий и статус контрольной точки.\n",encoding="utf-8")
copyfile("ci/CAMPAIGN_SYNCHRONIZATION_046.md","ci-runtime/CAMPAIGN_SYNCHRONIZATION_046.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.46.0 Campaign Synchronization overlay applied")
