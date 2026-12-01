"""CST 0.26.0: bounded team signals and read-only shared supply overview."""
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
for dst in (Path("src"),root):
    copyfile("ci/cst_teamplay.hpp",dst/"cst_teamplay.hpp")
    copyfile("ci/cst_native_ui_260.hpp",dst/"cst_native_ui.hpp")
copyfile("ci/native_ui_260_test.cpp","tests/native_ui_test.cpp")
edit(server,'#include "cst_native_stash.hpp"','#include "cst_native_stash.hpp"\n#include "cst_teamplay.hpp"')
edit(server,"    bool campaign_guard=false;","    bool campaign_guard=false;\n    cst_teamplay::Store teamplay;")
edit(server,'world.story.host_changed();world.campaign_guard=false;','world.story.host_changed();world.campaign_guard=false;world.teamplay.clear();')
edit(server,'world.stash.scope_changed();world.travel.changed(id);world.story','world.stash.scope_changed();world.teamplay.remove(id);world.travel.changed(id);world.story')
edit(server,'if(op=="HIDE" && end(in)) { world.stash.scope_changed();','if(op=="HIDE" && end(in)) { world.stash.scope_changed();world.teamplay.remove(id);')
edit(server,'if(id){world.stash.leave(id);world.travel.leave(id);','if(id){world.stash.leave(id);world.teamplay.remove(id);world.travel.leave(id);')
edit(server,'    if(op=="PARTYREAD" && end(in))return party_line(id);','''    if(op=="TEAMSIGNAL")return world.teamplay.set(id,world.players,in);
    if(op=="TEAMPLAYREAD" && end(in)){
        const auto status=world.stash.view(id); // existing sweep/persistence path; no item transfer
        auto team=cst_teamplay::report(world.teamplay,id,world.host,world.players,world.stash);
        // Never present a writable stash if the persistent backing store is faulty.
        if(status.rfind("ERR ",0)==0)team.frozen=true;
        return cst_teamplay::write(team);
    }
    if(op=="PARTYREAD" && end(in))return party_line(id);''')
edit(bridge,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_teamplay.hpp"')
# Teamplay requests share the party generation and the existing network worker.
edit(bridge,'void reset_party(){party_enabled=false;party_snapshot.clear();party_received={};++party_generation;}','''std::string teamplay_pending,teamplay_snapshot,teamplay_result;
bool teamplay_enabled=false,teamplay_busy=false;
Clock::time_point teamplay_received{};
void reset_party(){
    party_enabled=false;party_snapshot.clear();party_received={};++party_generation;
    teamplay_enabled=false;teamplay_busy=false;teamplay_pending.clear();
    teamplay_snapshot.clear();teamplay_result.clear();teamplay_received={};
}''')
edit(bridge,'                    if(!exchange(s.fd,"PARTYREAD",reply)){report("ERROR party read");return;}','''                    std::string signal;bool poll_team=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        poll_team=teamplay_enabled&&generation==party_generation&&!hide_pending;
                        if(poll_team){signal.swap(teamplay_pending);teamplay_busy=!signal.empty();}
                    }
                    if(poll_team){
                        if(!signal.empty()){
                            if(!exchange(s.fd,signal,reply)){report("ERROR team signal");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(generation==party_generation){teamplay_result=reply;teamplay_busy=false;}
                        }
                        if(!exchange(s.fd,"TEAMPLAYREAD",reply)){report("ERROR team play");return;}
                        cst_teamplay::Report team;const bool ok=cst_teamplay::parse(reply,team);
                        std::lock_guard<std::mutex> l(data);
                        if(generation==party_generation&&teamplay_enabled&&!hide_pending){
                            if(ok&&team.self==current_self&&team.host==current_host){
                                teamplay_snapshot=reply;teamplay_received=Clock::now();
                            }else{teamplay_snapshot.clear();teamplay_received={};}
                        }
                    }
                    if(!exchange(s.fd,"PARTYREAD",reply)){report("ERROR party read");return;}''')
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_teamplay_read(char* output,unsigned capacity);
CST_API int cst_teamplay_signal(unsigned long long epoch,int signal);
CST_API int cst_teamplay_result(char* output,unsigned capacity);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write("\n"+Path("ci/cst_teamplay_api.inc").read_text(encoding="utf-8"))
edit(hook,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_teamplay.hpp"')
edit(hook,"    NativeReady campaign_mode=nullptr;",'''    NativeReady campaign_mode=nullptr;
    Status teamplay_read=nullptr,teamplay_result=nullptr;
    NativeReady teamplay_signal=nullptr;
    bool teamplay_report(cst_teamplay::Report& r){
        char b[512]{};
        return teamplay_read&&teamplay_read(b,sizeof(b))>0&&cst_teamplay::parse(b,r);
    }''')
edit(hook,'        }else if(action==cst_native_ui::Action::CampaignGuard){','''        }else if(action==cst_native_ui::Action::TeamSignal){
            if(teamplay_signal&&teamplay_signal(c.epoch,int(native_panel.signal)))
                native_notice="Team signal queued.";
            else native_notice="Signal unavailable or pending.";
        }else if(action==cst_native_ui::Action::CampaignGuard){''')
edit(hook,'        char campaign_reply[256]{};','''        char team_reply[256]{};
        if(teamplay_result&&teamplay_result(team_reply,sizeof(team_reply))>0)
            native_notice=std::string("Server: ")+team_reply;
        char campaign_reply[256]{};''')
edit(hook,'        case Page::Team:\n            if(!c.connected){row("No current roster");break;}','''        case Page::Team:{
            if(!c.connected){row("No current roster");break;}
            cst_teamplay::Report team;
            const bool available=teamplay_report(team)&&team.self==c.self&&team.host==c.host;
            row(std::string("Signal: ")+cst_teamplay::label(static_cast<cst_teamplay::Signal>(native_panel.signal)));
            row("Enter: select / R: send or clear");''')
edit(hook,'                row(cst_party::display(m,roster.host)+(m.id==roster.self?" [YOU]":""));','''                auto name=cst_party::display(m,roster.host)+(m.id==roster.self?" [YOU]":"");
                auto it=team.signals.find(m.id);
                if(available&&it!=team.signals.end()&&it->second!=cst_teamplay::Signal::None)
                    name+=" | "+std::string(cst_teamplay::label(it->second));
                row(name);''')
edit(hook,'        case Page::Campaign:{','''        }
        case Page::Campaign:{''')
edit(hook,'        case Page::Display:','''        case Page::Supplies:{
            cst_teamplay::Report team;
            if(!c.connected||!teamplay_report(team)||team.self!=c.self||team.host!=c.host){row("Supply overview unavailable");break;}
            row(team.frozen?"Stash: FROZEN / unavailable":"Stash: OPEN");
            row("Bread: "+std::to_string(team.bread));
            row("Bandage: "+std::to_string(team.bandage));
            row("Medkit: "+std::to_string(team.medkit));
            row("Uncertain transfers: "+std::to_string(team.uncertain));
            row("Read-only overview; cst_stash for transfers.");
            break;
        }
        case Page::Display:''')
edit(hook,'campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;',
    'teamplay_read=nullptr;teamplay_result=nullptr;teamplay_signal=nullptr;campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;')
edit(hook,'        campaign_mode=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_campaign_mode"));','''        campaign_mode=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_campaign_mode"));
        teamplay_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_teamplay_read"));
        teamplay_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_teamplay_result"));
        teamplay_signal=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_teamplay_signal"));''')
edit(hook,'        party_lines.push_back("TEAM "+std::to_string(party_view.members.size())+"/4");','''        cst_teamplay::Report team;
        const bool team_ok=teamplay_report(team)&&team.self==party_view.self&&team.host==party_view.host;
        party_lines.push_back("TEAM "+std::to_string(party_view.members.size())+"/4");''')
edit(hook,'            party_lines.push_back(std::move(row));','''            auto signal=team.signals.find(m.id);
            if(team_ok&&signal!=team.signals.end()&&signal->second!=cst_teamplay::Signal::None)
                row+=" | "+std::string(cst_teamplay::label(signal->second));
            party_lines.push_back(std::move(row));''')
edit(hook,'row("CLEAR SKY TOGETHER 0.25.0",','row("CLEAR SKY TOGETHER 0.26.0",')
edit(hook,"[CST 0.25.0] frame hook active:","[CST 0.26.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.25.0","0.26.0")
copyfile("ci/teamplay_test.cpp","tests/teamplay_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_teamplay_test tests/teamplay_test.cpp)\nadd_test(NAME teamplay COMMAND cst_teamplay_test)\n")
old=Path("ci-runtime/CST_0.25.0_README.txt")
new=old.with_name("CST_0.26.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.25.0 - Campaign Integration","0.26.0 - Cooperative Gameplay",1)+"""

Cooperative Gameplay: F9 / Team, Enter cycles the selected signal
(None, Wait, Regroup, Need supplies, Thanks); R submits it. Signals are
server-owned, one per player, last 30 seconds, and are removed on map
change, unloading, disconnect, host change or inactive player. Requests
require fresh player presence; rate limit one per second. Signals are
informational only and appear in team HUD and menu. F9 / Supplies shows
read-only counts of bread, bandage and medkit, frozen status and uncertain
transfers. Existing cst_stash commands and transaction protections remain
unchanged. No automatic item grants, refunds or native actions.
Windows build and two-PC validation pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.25.0","0.26.0")+
    "\n0.26.0: F9 / Team — Enter выбирает сигнал, R отправляет или убирает его; "
    "Supplies показывает состояние тайника без изменения предметов. Сборка вручную.\n",encoding="utf-8")
print("CST 0.26.0 Cooperative Gameplay overlay applied")
