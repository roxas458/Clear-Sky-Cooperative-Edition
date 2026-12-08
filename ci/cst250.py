"""CST 0.25.0: explicit host campaign gate for voluntary group travel."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
menu=root/"MainMenu.cpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_campaign_gate.hpp",dst/"cst_campaign_gate.hpp")
    copyfile("ci/cst_native_ui_250.hpp",dst/"cst_native_ui.hpp")
copyfile("ci/native_ui_250_test.cpp","tests/native_ui_test.cpp")
# Guard only the existing voluntary group travel path. Once consent has
# been granted, a player's unload must not strand the remaining members.
edit("src/cst_travel.hpp","Clock::time_point now = Clock::now()) {",
    "Clock::time_point now = Clock::now(), bool campaign_allowed = true) {")
edit("src/cst_travel.hpp","        for (const auto& member : players) {\n            auto& accepted = votes.at(member.first);",
    "        if(!campaign_allowed)return \"TRAVEL WAIT CAMPAIGN\";\n        for (const auto& member : players) {\n            auto& accepted = votes.at(member.first);")
edit(server,'#include "cst_travel.hpp"','#include "cst_travel.hpp"\n#include "cst_campaign_gate.hpp"')
edit(server,"    cst_travel::Council travel;","    cst_travel::Council travel;\n    bool campaign_guard=false;")
edit(server,"world.story.host_changed();","world.story.host_changed();world.campaign_guard=false;")
edit(server,'    if(op=="TRAVEL") return world.travel.process(id,world.host,world.players,in);',
    '''    if(op=="CAMPAIGNREAD" && end(in))
        return cst_campaign_gate::write(cst_campaign_gate::evaluate(world.story,world.host,world.players,world.campaign_guard));
    if(op=="CAMPAIGNMODE") return cst_campaign_gate::set_mode(world.campaign_guard,id,world.host,in);
    if(op=="TRAVEL"){
        const auto now=cst_travel::Clock::now();
        const bool allowed=!world.campaign_guard||
            cst_campaign_gate::evaluate(world.story,world.host,world.players,true,now).allowed();
        return world.travel.process(id,world.host,world.players,in,now,allowed);
    }''')
# Existing story poll is used only when requested by the 0.25 client.
# Old protocol mocks and legacy clients never issue the new commands.
edit(bridge,'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_campaign_gate.hpp"')
edit(bridge,"void reset_story(){",'''std::string campaign_pending,campaign_snapshot,campaign_result;
bool campaign_enabled=false,campaign_busy=false;
Clock::time_point campaign_received{};
void reset_story(){
    campaign_pending.clear();campaign_snapshot.clear();campaign_result.clear();
    campaign_enabled=false;campaign_busy=false;campaign_received={};''')
edit(bridge,'                    if(!exchange(s.fd,"STORYREAD",reply)){report("ERROR story read");return;}',
    '''                    std::string mode_command;bool campaign_poll=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        campaign_poll=campaign_enabled&&gen==story_generation&&!hide_pending;
                        if(campaign_poll){mode_command.swap(campaign_pending);campaign_busy=!mode_command.empty();}
                    }
                    if(campaign_poll){
                        if(!mode_command.empty()){
                            if(!exchange(s.fd,mode_command,reply)){report("ERROR campaign mode");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(gen==story_generation){campaign_result=reply;campaign_busy=false;}
                        }
                        if(!exchange(s.fd,"CAMPAIGNREAD",reply)){report("ERROR campaign read");return;}
                        cst_campaign_gate::Report r;const bool ok=cst_campaign_gate::parse(reply,r);
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation&&campaign_enabled&&!hide_pending){
                            if(ok&&r.host==current_host&&r.rows.count(current_self)){
                                campaign_snapshot=reply;campaign_received=Clock::now();
                            }else{campaign_snapshot.clear();campaign_received={};}
                        }
                    }
                    if(!exchange(s.fd,"STORYREAD",reply)){report("ERROR story read");return;}''')
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_campaign_read(char* output,unsigned capacity);
CST_API int cst_campaign_mode(unsigned long long epoch,int desired);
CST_API int cst_campaign_result(char* output,unsigned capacity);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write("\n"+Path("ci/cst_campaign_gate_api.inc").read_text(encoding="utf-8"))
edit(hook,'#include "cst_campaign_sync.hpp"','#include "cst_campaign_sync.hpp"\n#include "cst_campaign_gate.hpp"')
edit(hook,"    NativeReady native_ready=nullptr;",'''    NativeReady native_ready=nullptr;
    Status campaign_read=nullptr,campaign_result=nullptr;
    NativeReady campaign_mode=nullptr;
    bool campaign_report(cst_campaign_gate::Report& r){
        char b[512]{};
        return campaign_read&&campaign_read(b,sizeof(b))>0&&cst_campaign_gate::parse(b,r);
    }''')
edit(hook,"        }else if(action==cst_native_ui::Action::Fetch){",'''        }else if(action==cst_native_ui::Action::CampaignGuard){
            cst_campaign_gate::Report r;
            if(campaign_mode&&campaign_report(r)&&campaign_mode(c.epoch,r.guard?0:1))
                native_notice="Campaign mode requested; awaiting server.";
            else native_notice="Campaign mode unavailable or request pending.";
        }else if(action==cst_native_ui::Action::Fetch){''')
edit(hook,"        if(watching_checkpoint)checkpoint_frame();",
    '''        if(watching_checkpoint)checkpoint_frame();
        char campaign_reply[256]{};
        if(campaign_result&&campaign_result(campaign_reply,sizeof(campaign_reply))>0)
            native_notice=std::string("Server: ")+campaign_reply;''')
edit(hook,'        case Page::Campaign:\n            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");',
    '''        case Page::Campaign:{
            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");''')
edit(hook,'''            row("R: Ready   U: Not ready");
            row("Server validates journal alignment.");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        case Page::Checkpoint:''',
    '''            row("R: Ready   U: Not ready");
            cst_campaign_gate::Report r;
            if(c.connected&&campaign_report(r)){
                row(std::string("Strict travel: ")+(r.guard?"ON":"OFF"));
                row("Campaign ready: "+std::to_string(r.ready())+"/"+std::to_string(r.rows.size()));
                row("Host map: "+r.map);
                if(r.goal)row("Host task: "+r.active+" / goal "+std::to_string(r.goal));
                for(const auto& member:roster.members){
                    auto it=r.rows.find(member.id);
                    if(it!=r.rows.end())row(cst_party::display(member,roster.host)+": "+cst_campaign_gate::label(it->second));
                }
            }else row("Campaign consensus unavailable");
            if(c.self&&c.self==c.host)row("G: toggle strict group travel");
            row("Resume gameplay to refresh journals.");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        }
        case Page::Checkpoint:''')
edit(hook,"native_roster=nullptr;native_fetch=nullptr;native_ready=nullptr;",
    "campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;native_roster=nullptr;native_fetch=nullptr;native_ready=nullptr;")
edit(hook,'        native_ready=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_ui_ready"));',
    '''        native_ready=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_ui_ready"));
        campaign_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_read"));
        campaign_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_result"));
        campaign_mode=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_campaign_mode"));''')
# Request campaign reports during gameplay as well as in the pause menu.
edit(hook,'        story_local=j;const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());',
    '''        story_local=j;const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());
        cst_campaign_gate::Report campaign;
        campaign_report(campaign);''')
# Report history truncation instead of silently implying a complete event stream.
edit(hook,'        for(const auto& e:v.events){\n            if(e.seq<=story_event_cursor)continue;',
    '        if(!v.events.empty()&&v.events.front().seq>story_event_cursor&&v.events.front().seq-story_event_cursor>1)\n            Msg("[CST campaign] Event history gap; use current journal comparison, not old event replay.");\n        for(const auto& e:v.events){\n            if(e.seq<=story_event_cursor)continue;')
edit(hook,'        story_view=std::move(v);',
    '''        if(campaign.guard)story_hud+=" | Campaign "+std::to_string(campaign.ready())+"/"+std::to_string(campaign.rows.size());
        story_view=std::move(v);''')
edit(hook,"if(k<0||k>6)return false;","if(k<0||k>7)return false;")
edit(menu,"    case SDL_SCANCODE_U:return 6;","    case SDL_SCANCODE_U:return 6;\n    case SDL_SCANCODE_G:return 7;")
edit(hook,'row("CLEAR SKY TOGETHER 0.24.0",','row("CLEAR SKY TOGETHER 0.25.0",')
edit(hook,"[CST 0.24.0] frame hook active:","[CST 0.25.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.24.0","0.25.0")
copyfile("ci/campaign_gate_test.cpp","tests/campaign_gate_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_gate_test tests/campaign_gate_test.cpp)\nadd_test(NAME campaign_gate COMMAND cst_campaign_gate_test)\n")
old=Path("ci-runtime/CST_0.24.0_README.txt")
new=old.with_name("CST_0.25.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.24.0 - Stability Update","0.25.0 - Campaign Integration",1)+"""

Campaign Integration: F9 / Campaign displays server-side consensus for
each connected player. G (host only) requests strict group travel on/off.
Default OFF; host change and server restart reset it to OFF. R/U request
existing strict story readiness. Return to gameplay to refresh journals;
journals expire after four seconds without a report. A strict group
travel grant requires current complete matching journals, same loaded
map and ready status from all connected players in addition to the
existing matching-exit consent. Pending votes wait or expire normally.
Already granted travel survives the other participants unloading.
Only the optional CST group-travel path is affected; script-directed
transitions, local quest execution, dialogue choices, rewards and
individual saves remain local. No forced quest completion or script
replay. Existing legacy travel remains unchanged when strict mode is OFF.
Full Windows compilation and campaign playthrough remain pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.24.0","0.25.0")+
    "\n0.25.0: F9 / Campaign — готовность команды и причины расхождения. "
    "G у хоста включает строгие групповые переходы (по умолчанию выключено). "
    "Вернитесь в игру для обновления журналов. Сюжетные скрипты и диалоги пока локальные. "
    "Сборка вручную.\n",encoding="utf-8")
print("CST 0.25.0 Campaign Integration overlay applied")
