"""CST 0.19.0: full journal comparison, cooperative PDA focus, readiness and history."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_campaign_sync.hpp",dst/"cst_campaign_sync.hpp")
    p=dst/"cst_story.hpp"
    # Worst case: four journals of 256 80-byte keys, 2048 objectives each,
    # and 64 compact events, well below the new bounded transport capacity.
    edit(p,"task_limit=24, objective_limit=128, event_limit=12",
        "task_limit=256, objective_limit=2048, event_limit=64")
    edit(p,"capacity=16384;","capacity=256u*1024u;")
    edit(p,'(v.kind!="map"&&v.kind!="active"&&v.kind!="task"&&v.kind!="new")',
        '(v.kind!="map"&&v.kind!="active"&&v.kind!="task"&&v.kind!="new"&&v.kind!="objective"&&v.kind!="selection"&&v.kind!="removed")')
    # Preserve the old root event for legacy diagnostic consumers; add
    # actual objective index/state changes and selection/removal notices.
    edit(p,'''                    else if(!(p->second==row.second))event(row.first,"task",std::string(1,p->second.goals[0]),std::string(1,row.second.goals[0]));
                }''',
        '''                    else if(!(p->second==row.second)){
                        const auto& before=p->second;const auto& after=row.second;
                        event(row.first,"task",std::string(1,before.goals[0]),std::string(1,after.goals[0]));
                        if(before.type==after.type&&before.goals.size()==after.goals.size()){
                            for(unsigned n=0;n<before.goals.size();++n)
                                if(before.goals[n]!=after.goals[n])
                                    event(row.first,"objective",std::to_string(n)+"_"+before.goals[n],std::to_string(n)+"_"+after.goals[n]);
                            if(before.active!=after.active)
                                event(row.first,"selection",std::to_string(before.active),std::to_string(after.active));
                        }
                    }
                }
                if(old.complete&&j.complete)for(const auto& row:old.tasks)
                    if(!j.tasks.count(row.first))event(row.first,"removed",std::string(1,row.second.goals[0]),"-");''')
    edit(p,'struct Event {','''inline bool full_aligned(const Journal& host,const Journal& guest){
    if(!host.complete||!guest.complete||host.map!=guest.map||host.active!=guest.active||
       host.tasks.size()!=guest.tasks.size())return false;
    for(const auto& row:host.tasks){
        auto it=guest.tasks.find(row.first);
        if(it==guest.tasks.end()||row.second.type!=it->second.type||
           row.second.goals!=it->second.goals||row.second.goals.find('x')!=std::string::npos||
           (row.first==host.active&&row.second.active!=it->second.active))return false;
    }
    return true;
}
struct Event {''')
    edit(p,'std::string mark(unsigned id,unsigned host,std::istream& in){',
        'std::string mark(unsigned id,unsigned host,std::istream& in,bool full=false){')
    edit(p,'if(ready&&!aligned(h->second.journal,me->second.journal))return "ERR story_not_aligned";',
        '''if(ready&&full&&!full_aligned(h->second.journal,me->second.journal))return "ERR story_full_not_aligned";
        if(ready&&!full&&!aligned(h->second.journal,me->second.journal))return "ERR story_not_aligned";''')
# Legacy readiness stays compatible; the game UI requests strict readiness.
edit(server,'    if(op=="STORYREADY") return world.story.mark(id,world.host,in);',
    '''    if(op=="STORYREADY") return world.story.mark(id,world.host,in);
    if(op=="STORYFULLREADY") return world.story.mark(id,world.host,in,true);''')
edit(bridge,'if(s.size()>4096||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;\n        std::istringstream in(s);\n        if(!(in>>op)||op!="STORYSCAN"',
    'if(s.size()>65536||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;\n        std::istringstream in(s);\n        if(!(in>>op)||op!="STORYSCAN"')
edit(bridge,'op!="STORYREADY"||ready>1',
    '(op!="STORYREADY"&&op!="STORYFULLREADY")||ready>1')
# The existing bridge accepts large line responses since 0.16.8.
edit(hook,'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_campaign_sync.hpp"')
edit(hook,'    uint64_t story_revision=0;',
    '''    uint64_t story_revision=0,story_event_cursor=0;
    unsigned story_seen_host=0;
    bool story_follow=true,story_event_baseline=false;
    std::string story_focus_stamp;
    cst_story::Journal story_local;''')
edit(hook,'void reset_story_view(){story_view={};story_hud.clear();next_story={};story_revision=0;}',
    '''void reset_story_view(){
        story_view={};story_local={};story_hud.clear();next_story={};story_revision=0;
        story_event_cursor=0;story_seen_host=0;story_event_baseline=false;story_focus_stamp.clear();
    }
    void story_compare_console(){
        auto h=story_view.members.find(story_view.host);
        if(h==story_view.members.end()||story_local.map.empty()){
            Msg("[CST story] Waiting for a fresh local and host journal");return;
        }
        const auto report=cst_campaign_sync::compare(h->second.journal,story_local);
        Msg("[CST story] matched tasks=%u objectives=%u/%u full=%d map=%d selection=%d",
            report.tasks_matched,report.objectives_matched,report.objectives_total,report.complete?1:0,
            report.same_map?1:0,report.selection?1:0);
        Msg("[CST story] missing=%u extra=%u shape=%u objectives=%u unknown=%u",
            report.missing,report.extra,report.shape,report.objective,report.unknown);
        for(const auto& d:report.details)
            Msg("[CST story] %s: %s goal=%u host=%c local=%c",d.task.c_str(),
                cst_campaign_sync::label(d.kind),d.objective,d.host,d.guest);
        if(!report.aligned())
            Msg("[CST story] Complete local prerequisites or use a trusted host campaign checkpoint. No forced completion.");
    }
    void story_events(const cst_story::Snapshot& v){
        if(!story_event_baseline||story_seen_host!=v.host||
           (!v.events.empty()&&v.events.back().seq<story_event_cursor)){
            story_seen_host=v.host;story_event_baseline=true;
            story_event_cursor=v.events.empty()?0:v.events.back().seq;
            story_focus_stamp.clear();return;
        }
        for(const auto& e:v.events){
            if(e.seq<=story_event_cursor)continue;
            if(e.kind=="new"||e.kind=="objective"||e.kind=="removed"||e.kind=="active")
                Msg("[CST campaign event] %s %s %s -> %s",e.kind.c_str(),e.task.c_str(),e.before.c_str(),e.after.c_str());
            story_event_cursor=e.seq;
        }
    }
    void story_apply_focus(CLevel& level,const cst_story::Journal& local,const cst_story::Journal& host){
        if(!story_follow||!world_role||world_role()!=1||Device.Paused())return;
        auto* actor=smart_cast<CActor*>(level.CurrentEntity());
        if(!actor||!actor->g_Alive()||level.CurrentControlEntity()!=actor||
           actor->IsTalking()||actor->IsTrading())return;
        const auto it=host.tasks.find(host.active);
        if(it==host.tasks.end()){story_focus_stamp.clear();return;}
        const std::string stamp=host.map+"|"+host.active+"|"+std::to_string(it->second.active)+"|"+it->second.goals;
        if(story_focus_stamp==stamp)return;
        if(cst_story::aligned(host,local)){story_focus_stamp=stamp;return;}
        cst_campaign_sync::Focus focus;
        if(!cst_campaign_sync::focus(host,local,focus))return;
        // Revalidate the actual engine task immediately before selecting it.
        // SetActiveTask changes native PDA tracking only; no task callbacks,
        // reward grants, info-portions, or task completion are invoked.
        auto& manager=level.GameTaskManager();
        CGameTask* target=nullptr;
        unsigned found=0;
        for(const auto& row:manager.GetGameTasks())
            if(row.task_id.c_str()&&focus.task==row.task_id.c_str()){
                ++found;target=row.game_task;
            }
        if(found!=1||!target||target->GetTaskType()!=eTaskTypeStoryline||
           target->GetTaskState()!=eTaskStateInProgress||
           target->GetObjectivesCount()!=it->second.goals.size()||
           focus.objective>=target->GetObjectivesCount())return;
        for(unsigned n=0;n<it->second.goals.size();++n)
            if(unsigned(target->ObjectiveState((TASK_OBJECTIVE_ID)n))!=unsigned(it->second.goals[n]-'0'))return;
        manager.SetActiveTask(target,(TASK_OBJECTIVE_ID)focus.objective);
        story_focus_stamp=stamp;
        Msg("[CST story] Native PDA now tracks %s objective %u",focus.task.c_str(),focus.objective);
    }''')
edit(hook,'''        if(cmd=="ready"||cmd=="unready"){''',
    '''        if(cmd=="compare"){story_compare_console();return;}
        if(cmd=="follow"||cmd=="follow on"){
            story_follow=true;story_focus_stamp.clear();Msg("[CST story] Follow host PDA enabled");return;
        }
        if(cmd=="follow off"){story_follow=false;Msg("[CST story] Follow host PDA disabled");return;}
        if(cmd=="ready"||cmd=="unready"){''')
edit(hook,'const auto request="STORYREADY "+std::to_string(story_view.revision)',
    'const auto request="STORYFULLREADY "+std::to_string(story_view.revision)')
edit(hook,'Msg("[CST story] list | ready | unready | help. No automatic quest completion.");',
    'Msg("[CST story] list | compare | follow on | follow off | ready | unready | help. No automatic quest completion.");')
edit(hook,'if(!world_role()){story_view={};story_hud=" | story: waiting";return;}',
    'if(!world_role()){reset_story_view();story_hud=" | story: waiting";return;}')
edit(hook,'const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());',
    'story_local=j;const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());')
edit(hook,'char buf[cst_story::capacity]{};',
    'std::vector<char> buf(cst_story::capacity);')
edit(hook,'story_read(buf,sizeof(buf))<=0||!cst_story::parse(buf,v)',
    'story_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!cst_story::parse(buf.data(),v)')
edit(hook,'story_view={};story_hud=" | story: waiting";return;',
    'story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";return;')
edit(hook,'''        unsigned ready=0,aligned=0;
        for(const auto& row:v.members){
            if(row.second.ready)++ready;
            if(h!=v.members.end()&&cst_story::aligned(h->second.journal,row.second.journal))++aligned;
        }
        story_hud=" | story: "+std::to_string(aligned)+"/"+std::to_string(v.total)+" aligned, "+std::to_string(ready)+" ready";''',
    '''        unsigned ready=0,aligned=0;
        story_events(v);
        for(const auto& row:v.members){
            const bool full=h!=v.members.end()&&cst_story::full_aligned(h->second.journal,row.second.journal);
            if(full)++aligned;
            if(full&&row.second.ready)++ready;
        }
        story_hud=" | Story "+std::to_string(aligned)+"/"+std::to_string(v.total)+" matched, "+std::to_string(ready)+" ready";
        if(h!=v.members.end()){
            const auto report=cst_campaign_sync::compare(h->second.journal,j);
            story_hud+=" | Goals "+std::to_string(report.objectives_matched)+"/"+std::to_string(report.objectives_total);
            if(!report.complete)story_hud+=" partial";
            if(!report.same_map)story_hud+=" different map";
            if(report.missing||report.extra||report.shape||report.objective||report.unknown)
                story_hud+=" | Story differs";
            story_apply_focus(level,j,h->second.journal);
        }''')

# Tests retain historical protocol coverage; new tests cover full comparison
# and expanded journals. No build is launched by this overlay.
edit(hook,"[CST 0.18.0] frame hook active:","[CST 0.19.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.18.0","0.19.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire"):
    edit(f"tests/{name}_test.py","0.18.0","0.19.0")
p=Path("ci/native_stash_wire_test.py")
Path("tests/native_stash_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.18.0","0.19.0"),encoding="utf-8")
copyfile("ci/campaign_sync_test.cpp","tests/campaign_sync_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_sync_test tests/campaign_sync_test.cpp)\nadd_test(NAME campaign_sync COMMAND cst_campaign_sync_test)\n")
old=Path("ci-runtime/CST_0.18.0_README.txt")
new=old.with_name("CST_0.19.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.18.0 - Shared World Inventory","0.19.0 - Story Together",1)+"""

Campaign journal: 256 tasks / 2048 objective states per player, complete
journal comparison, 64 recent host changes with per-objective events,
missing/extra/different/unknown status and strict cooperative readiness.
Native PDA automatically follows a matching host active main task and
objective on the guest when local task states match; follow can be disabled.
Only real existing tasks with identical known state are selected via
CGameTaskManager::SetActiveTask. No forced quest grant/completion, Lua
callbacks, rewards, info portions or NPC dialog choices. For real progress
divergence, finish local prerequisites or use a trusted host checkpoint;
loading a checkpoint copies the host's character and world, not a merge.
cst_story list / compare / follow on / follow off / ready / unready
Readiness is advisory, not a mandatory lock on map transitions.
Networked mode enables the campaign journal automatically.
Windows build and two-PC validation remain pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.18.0","0.19.0")+
    "\n0.19.0: расширенный сюжетный журнал, сверка заданий и целей, "
    "автоматический выбор совпадающей активной цели в КПК гостя, строгая готовность команды. "
    "cst_story compare / follow on / follow off. Сюжетные скрипты и награды не копируются. "
    "Сборка вручную.\n",encoding="utf-8")
print("CST 0.19.0 story together overlay applied")
