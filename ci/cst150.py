"""CST 0.15.0 Story Together: shared quest journal and player readiness."""
from pathlib import Path
import shutil

def edit(path, replacements):
    p=Path(path);s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: expected one anchor, found {s.count(old)}: {old[:100]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

root=Path("upstream/src/xrGame")
for folder in (Path("src"),root):
    shutil.copyfile("ci/cst_story.hpp",folder/"cst_story.hpp")
edit("CMakeLists.txt",[("VERSION 0.14.0","VERSION 0.15.0")])
edit("src/server.cpp",[
    ('#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_story.hpp"'),
    ('    cst_inter::Store interactions;','    cst_inter::Store interactions;\n    cst_story::Store story;'),
    ('world.inventory.join(id);','world.inventory.join(id); world.story.joined();'),
    ('if(p.level!=level) {world.coop.remove(id);','if(p.level!=level) {world.story.remove(id);world.coop.remove(id);'),
    ('if(op=="HIDE" && end(in)) {','if(op=="HIDE" && end(in)) { world.story.remove(id);'),
    ('if(id)world.inventory.leave(id);','if(id){world.inventory.leave(id);world.story.remove(id);world.story.joined();}'),
    ('world.alife.host_changed(); world.coop.host_changed(); world.interactions.clear();','world.alife.host_changed(); world.coop.host_changed(); world.interactions.clear(); world.story.host_changed();'),
    ('    if(op=="INTERREAD" && end(in))','''    if(op=="STORYREAD" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());
    if(op=="STORYSCAN") return world.story.submit(id,world.host,world.players.at(id).level,in);
    if(op=="STORYREADY") return world.story.mark(id,world.host,in);
    if(op=="INTERREAD" && end(in))'''),
    ('Clear Sky Together 0.14.0 |','Clear Sky Together 0.15.0 |'),
])
edit("src/bridge.h",[
    ('CST_API void cst_stop();','''CST_API int cst_story_submit(const char* scan);
CST_API int cst_story_read(char* output,unsigned capacity);
CST_API int cst_story_mark(const char* command);
CST_API int cst_story_status(char* output,unsigned capacity);
CST_API void cst_stop();'''),
])
edit("src/bridge.cpp",[
    ('#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_story.hpp"'),
    ('void reset_inter(){','''std::string story_pending,story_snapshot,story_command,story_result;
bool story_busy=false,story_enabled=false;
uint64_t story_generation=0;
Clock::time_point story_received{};
void reset_story(){
    if(story_busy||!story_command.empty())story_result="ERR interrupted_read_story_before_retry";
    story_pending.clear();story_snapshot.clear();story_command.clear();story_busy=false;story_enabled=false;story_received={};++story_generation;
}
void reset_inter(){reset_story();'''),
    ('if(current_host!=host) { inter_snapshot.clear();','if(current_host!=host) { reset_story(); inter_snapshot.clear();'),
    ('auto next_inter=Clock::now();','auto next_inter=Clock::now(); auto next_story=Clock::now();'),
    ('            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});','''            if(Clock::now()>=next_story){
                next_story=Clock::now()+milliseconds(500);
                std::string scan,cmd;bool enabled=false;uint64_t gen=0;
                {std::lock_guard<std::mutex> l(data);
                    enabled=story_enabled;gen=story_generation;scan.swap(story_pending);cmd.swap(story_command);
                    if(!cmd.empty())story_busy=true;
                }
                if(enabled){
                    if(!scan.empty()&&!exchange(s.fd,scan,reply)){report("ERROR story upload");return;}
                    if(!cmd.empty()){
                        if(!exchange(s.fd,cmd,reply)){report("ERROR story readiness");return;}
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation){story_result=reply;story_busy=false;}
                    }
                    if(!exchange(s.fd,"STORYREAD",reply)){report("ERROR story read");return;}
                    cst_story::Snapshot story;const bool valid=cst_story::parse(reply,story);
                    std::lock_guard<std::mutex> l(data);
                    if(story_enabled&&gen==story_generation){
                        if(valid&&story.host==current_host){story_snapshot=reply;story_received=Clock::now();}
                        else {story_snapshot.clear();story_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});'''),
])
with Path("src/bridge.cpp").open("a",encoding="utf-8") as f:
    f.write("""
int cst_story_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;cst_story::Journal j;
        if(s.size()>4096||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op)||op!="STORYSCAN"||!cst_story::read(in,j)||!cst_story::end(in))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self)return 0;
        story_enabled=true;story_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_story_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(story_snapshot.empty()||Clock::now()-story_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(story_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_story_mark(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;uint64_t rev;unsigned ready;
        if(s.size()>64||s.find_first_of("\\r\\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op>>rev>>ready)||op!="STORYREADY"||ready>1||!cst_story::end(in))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!story_enabled||story_busy||!story_command.empty()||!story_result.empty())return 0;
        story_command=s;return 1;
    }catch(...){return 0;}
}
int cst_story_status(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(story_result.empty()){output[0]=0;return 0;}
        auto n=copy_world(story_result,output,capacity);if(n>=0)story_result.clear();return n;
    }catch(...){return -1;}
}
""")
edit(root/"cst_engine_hook.hpp",[
    ('#include "cst_interactions.hpp"','#include "cst_interactions.hpp"\n#include "cst_story.hpp"'),
    ('[CST 0.14.0] frame hook active:','[CST 0.15.0] frame hook active:'),
    ('    std::string hud_text;','''    std::string hud_text;
    WorldSubmit story_submit=nullptr,story_mark=nullptr;
    Status story_read=nullptr,story_status=nullptr;
    cst_story::Snapshot story_view;
    std::chrono::steady_clock::time_point next_story{};
    std::string story_hud;
    uint64_t story_revision=0;
    void reset_story_view(){story_view={};story_hud.clear();next_story={};story_revision=0;}
    void story_console(const char* args) {
        const std::string cmd=args?args:"";
        if(cmd=="ready"||cmd=="unready"){
            if(!story_view.host||!story_mark){Msg("[CST story] No current session journal");return;}
            const auto request="STORYREADY "+std::to_string(story_view.revision)+(cmd=="ready"?" 1":" 0");
            Msg(story_mark(request.c_str())?"[CST story] Readiness requested":"[CST story] Request pending or disconnected");
            return;
        }
        if(cmd=="help"){Msg("[CST story] list | ready | unready | help. No automatic quest completion.");return;}
        if(!story_view.host){Msg("[CST story] Waiting for host journal");return;}
        Msg("[CST story] host=%u revision=%llu players=%u",story_view.host,(unsigned long long)story_view.revision,story_view.total);
        auto h=story_view.members.find(story_view.host);
        for(const auto& row:story_view.members){
            const auto& j=row.second.journal;
            Msg("[CST story] player=%u map=%s active=%s ready=%u complete=%u",row.first,j.map.c_str(),j.active.c_str(),row.second.ready?1u:0u,j.complete?1u:0u);
            for(const auto& task:j.tasks){
                Msg("[CST story]   %s type=%u active_goal=%u goals=%s",task.first.c_str(),task.second.type,task.second.active,task.second.goals.c_str());
            }
            if(h!=story_view.members.end())Msg("[CST story] active quest aligned=%u",cst_story::aligned(h->second.journal,j)?1u:0u);
        }
        for(const auto& e:story_view.events)Msg("[CST story] #%llu %s %s %s -> %s",(unsigned long long)e.seq,e.kind.c_str(),e.task.c_str(),e.before.c_str(),e.after.c_str());
    }
    void story_frame(CLevel& level,const char* map,std::chrono::steady_clock::time_point now){
        if(!story_submit||!story_read||!story_status||!world_role||now<next_story)return;
        next_story=now+std::chrono::milliseconds(750);
        if(!world_role()){story_view={};story_hud=" | story: waiting";return;}
        char status_buf[256]{};
        if(story_status(status_buf,sizeof(status_buf))>0)Msg("[CST story] %s",status_buf);
        cst_story::Journal j;j.map=map;j.complete=true;
        const auto& registry=level.GameTaskManager().GetGameTasks();
        auto* active=level.GameTaskManager().ActiveTask(eTaskTypeStoryline);
        unsigned objectives=0;
        auto add_task=[&](const char* key,CGameTask* task){
            if(!key||!task||!cst_story::token(key)||j.tasks.count(key)){j.complete=false;return;}
            cst_story::Task t;
            t.type=(unsigned)task->GetTaskType();
            const auto n=(unsigned)task->GetObjectivesCount();
            t.active=(unsigned)task->ActiveObjectiveIdx();
            if(t.type>2||!n||t.active>=n||j.tasks.size()>=cst_story::task_limit||n>cst_story::objective_limit-objectives){j.complete=false;return;}
            for(unsigned k=0;k<n;++k){
                const auto state=(unsigned)task->ObjectiveState((TASK_OBJECTIVE_ID)k);
                t.goals.push_back(state<=2?char('0'+state):'x');
            }
            objectives+=n;j.tasks.emplace(key,std::move(t));
        };
        // Include active main quest first, then other in-progress tasks, then history.
        if(active){
            for(const auto& row:registry)if(row.game_task==active){
                add_task(row.task_id.c_str(),active);
                auto i=j.tasks.find(row.task_id.c_str()?row.task_id.c_str():"");
                if(i!=j.tasks.end()&&i->second.type==0&&i->second.goals[0]=='1')j.active=i->first;
                break;
            }
        }
        for(unsigned pass=0;pass<2;++pass)for(const auto& row:registry){
            if(!row.game_task){j.complete=false;continue;}
            if(row.game_task==active)continue;
            const bool progress=row.game_task->GetTaskState()==eTaskStateInProgress;
            if(progress!=(pass==0))continue;
            add_task(row.task_id.c_str(),row.game_task);
        }
        const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());
        char buf[cst_story::capacity]{};
        cst_story::Snapshot v;
        if(story_read(buf,sizeof(buf))<=0||!cst_story::parse(buf,v)||!v.host){
            story_view={};story_hud=" | story: waiting";return;
        }
        auto h=v.members.find(v.host);
        unsigned ready=0,aligned=0;
        for(const auto& row:v.members){
            if(row.second.ready)++ready;
            if(h!=v.members.end()&&cst_story::aligned(h->second.journal,row.second.journal))++aligned;
        }
        story_hud=" | story: "+std::to_string(aligned)+"/"+std::to_string(v.total)+" aligned, "+std::to_string(ready)+" ready";
        if(story_revision!=v.revision){
            story_revision=v.revision;
            Msg("[CST story] active=%s aligned=%u/%u ready=%u",h==v.members.end()?"-":h->second.journal.active.c_str(),aligned,v.total,ready);
        }
        story_view=std::move(v);
    }'''),
    ('interactions_enabled=false;doors_enabled=false;reset_interactions();','interactions_enabled=false;doors_enabled=false;reset_interactions(); story_submit=nullptr;story_mark=nullptr;story_read=nullptr;story_status=nullptr;reset_story_view();'),
    ('        Msg("[CST] network bridge started");','''        story_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_story_submit"));
        story_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_read"));
        story_mark=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_story_mark"));
        story_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_status"));
        Msg("[CST] story journal transport=%d",story_submit&&story_read&&story_mark&&story_status?1:0);
        Msg("[CST] network bridge started");'''),
    ('if(gate!=0) {hud_text.clear();reset_session();reset_interactions();}','if(gate!=0) {hud_text.clear();reset_session();reset_interactions();reset_story_view();}'),
    ('        interactions_frame(level,*actor,map.c_str(),now);','        interactions_frame(level,*actor,map.c_str(),now);\n        story_frame(level,map.c_str(),now);'),
    ('hud_text+=coop_hud+npc_hud+inter_hud;','hud_text+=coop_hud+npc_hud+inter_hud+story_hud;'),
    ('inline void interaction_command(const char* args) { hook.interaction_command(args); }','inline void interaction_command(const char* args) { hook.interaction_command(args); }\ninline void story_command(const char* args) { hook.story_console(args); }'),
    ('inline void interaction_command(const char*) {} }','inline void interaction_command(const char*) {} inline void story_command(const char*) {} }'),
])
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("\nvoid cst_story_console(const char* args) { cst_engine::story_command(args); }\n")
edit(root/"console_commands.cpp",[
    ('void CCC_RegisterCommands()\n{','''void cst_story_console(const char* args);
class CCC_CST_Story final:public IConsole_Command {
public:
    explicit CCC_CST_Story(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;}
    void Execute(pcstr args) override {cst_story_console(args);}
};
void CCC_RegisterCommands()
{'''),
    ('    CMD1(CCC_CST_Interactions, "cst_interactions");','    CMD1(CCC_CST_Interactions, "cst_interactions");\n    CMD1(CCC_CST_Story, "cst_story");'),
])
edit("src/cst_launcher.cpp",[("[CST 0.14.0]","[CST 0.15.0]")])
edit("src/cst_gui.cpp",[("CLEAR SKY TOGETHER  /  0.14.0","CLEAR SKY TOGETHER  /  0.15.0"),("CST_Launcher_014","CST_Launcher_015"),("CSTLauncher014","CSTLauncher015")])
for path in ("tests/session_test.py","tests/living_wire_test.py","tests/inventory_test.py","tests/interactions_test.py"):
    edit(path,[("Clear Sky Together 0.14.0","Clear Sky Together 0.15.0")])
shutil.copyfile("ci/story_test.py","tests/story_test.py")
runtime=Path("ci-runtime")
readme=runtime/"CST_0.14.0_README.txt"
s=readme.read_text(encoding="utf-8").replace("0.14.0 - Unified Launcher / Interaction Sync","0.15.0 - Story Together")
s+="""
Story Together: read-only native quest journal (main/side tasks, root and
objective states, active main task and active objective). 24 tasks / 128 total
objective states per player, active main task first, incomplete scans flagged.
Server records last 12 host journal changes; in-memory only. All clients
report independently, and matching active main task, objectives and map is
required for the readiness marker. Unknown states are never treated as matched.
Any changed journal, connection, level or stale member clears readiness.
Open console and use cst_story list, cst_story ready, cst_story unready.
State codes: 0 failed, 1 active, 2 complete, x unknown. Readiness is advisory,
not a gate on native level transitions. No quest callbacks, info-portions,
rewards, NPC dialog or task completion are applied to native saves. No shared
save files or unified A-Life yet. This feature is automatically enabled for
networked game clients; no new launcher checkbox or CMD file.
"""
(runtime/"CST_0.15.0_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.15.0 story journal overlay applied")
