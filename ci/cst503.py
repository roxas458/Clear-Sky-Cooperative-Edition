"""CST 0.50.3: cooperative lobby."""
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
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_lobby.hpp",dst/"cst_lobby.hpp")
copyfile("ci/lobby_test.cpp","tests/lobby_test.cpp")
edit(server,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_lobby.hpp"')
edit(server,'    cst_revision::Campaign campaign_revision;','    cst_revision::Campaign campaign_revision;\n    cst_lobby::Room lobby;')
edit(server,'        return "OK JOIN "+std::to_string(id)+" "+std::to_string(world.host);',
    '        world.lobby.invalidate();\n        return "OK JOIN "+std::to_string(id)+" "+std::to_string(world.host);')
edit(server,'world.players.erase(id);','if(id)world.lobby.invalidate(); world.players.erase(id);')
edit(server,'if(op=="HIDE" && end(in)) {','if(op=="HIDE" && end(in)) { world.lobby.invalidate();')
edit(server,'    if(op=="PARTYREAD" && end(in))return party_line(id);',
    '''    if(op=="LOBBYREAD"||op=="LOBBYREADY"||op=="LOBBYSTART"||op=="LOBBYREOPEN"){
        cst_party::Snapshot roster;
        if(!cst_party::parse(party_line(id),roster))return "ERR lobby_unavailable";
        world.lobby.sync(roster);
        if(op=="LOBBYREAD")return end(in)?cst_lobby::encode(world.lobby.view(id)):"ERR lobby_arguments";
        std::string value;uint64_t revision=0;
        if(!(in>>value)||!cst_lobby::number(value,revision))return "ERR lobby_arguments";
        auto action=op=="LOBBYSTART"?cst_lobby::Action::Start:cst_lobby::Action::Reopen;
        if(op=="LOBBYREADY"){
            std::string ready;if(!(in>>ready)||(ready!="0"&&ready!="1"))return "ERR lobby_arguments";
            action=ready=="1"?cst_lobby::Action::Ready:cst_lobby::Action::Unready;
        }
        if(!end(in))return "ERR lobby_arguments";
        return world.lobby.request(id,revision,action);
    }
    if(op=="PARTYREAD" && end(in))return party_line(id);''')
edit(bridge,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_lobby.hpp"')
edit(bridge,'void reset_story(){','''std::string lobby_pending,lobby_snapshot,lobby_result;
bool lobby_enabled=false,lobby_busy=false;
Clock::time_point lobby_received{};
void reset_story(){
    lobby_pending.clear();lobby_snapshot.clear();lobby_result.clear();
    lobby_enabled=false;lobby_busy=false;lobby_received={};''')
edit(bridge,'                    if(!exchange(s.fd,"STORYREAD",reply)){report("ERROR story read");return;}',
    '''                    std::string lobby_cmd;bool lobby_poll=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        lobby_poll=lobby_enabled&&gen==story_generation&&!hide_pending;
                        if(lobby_poll){lobby_cmd.swap(lobby_pending);lobby_busy=!lobby_cmd.empty();}
                    }
                    if(lobby_poll){
                        if(!lobby_cmd.empty()){
                            if(!exchange(s.fd,lobby_cmd,reply)){report("ERROR lobby action");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(gen==story_generation){
                                cst_lobby::View result;
                                lobby_result=cst_lobby::decode(reply,result)?"OK lobby action":reply.substr(0,120);
                                lobby_busy=false;
                            }
                        }
                        if(!exchange(s.fd,"LOBBYREAD",reply)){report("ERROR lobby read");return;}
                        cst_lobby::View view;const bool valid=cst_lobby::decode(reply,view);
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation&&lobby_enabled&&!hide_pending){
                            if(valid&&view.self==current_self&&view.host==current_host){
                                lobby_snapshot=reply;lobby_received=Clock::now();
                            }else{lobby_snapshot.clear();lobby_received={};}
                        }
                    }
                    if(!exchange(s.fd,"STORYREAD",reply)){report("ERROR story read");return;}''')
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_lobby_read(char* output,unsigned capacity);
CST_API int cst_lobby_action(unsigned long long epoch,int action);
CST_API int cst_lobby_result(char* output,unsigned capacity);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:f.write("\n"+Path("ci/cst_lobby_api.inc").read_text(encoding="utf-8"))
# Keep existing F9 tabs and key bindings. Add Lobby before Display.
for dst in (Path("src"),root):
    ui=dst/"cst_native_ui.hpp"
    edit(ui,"Network, Supplies, Display, Count","Network, Supplies, Lobby, Display, Count")
    edit(ui,"None, Ready, Unready, Fetch, CampaignGuard, TeamSignal","None, Ready, Unready, Fetch, CampaignGuard, TeamSignal, LobbyReady, LobbyUnready, LobbyStart, LobbyReopen")
    edit(ui,"if(page==Page::Campaign&&usable(c)&&c.self==c.host)action=Action::CampaignGuard;",
        '''if(page==Page::Campaign&&usable(c)&&c.self==c.host)action=Action::CampaignGuard;
            else if(page==Page::Lobby&&usable(c)&&c.self==c.host)action=Action::LobbyReopen;''')
    edit(ui,"action=k==Key::Ready?Action::Ready:Action::Unready;",
        '''action=k==Key::Ready?Action::Ready:Action::Unready;
            else if(page==Page::Lobby&&usable(c))
                action=k==Key::Ready?Action::LobbyReady:Action::LobbyUnready;''')
    edit(ui,"}else if(page==Page::Checkpoint&&usable(c)){",
        '''}else if(page==Page::Lobby&&usable(c)&&c.self==c.host){
                action=Action::LobbyStart;cancel();
            }else if(page==Page::Checkpoint&&usable(c)){''')
    edit(ui,'        case Page::Display:return "DISPLAY";','        case Page::Lobby:return "LOBBY";\n        case Page::Display:return "DISPLAY";')
edit(hook,'#include "cst_native_ui.hpp"','#include "cst_native_ui.hpp"\n#include "cst_lobby.hpp"')
edit(hook,'    NativeReady native_ready=nullptr;',
    '''    NativeReady native_ready=nullptr;
    Status lobby_read=nullptr,lobby_result=nullptr;
    NativeReady lobby_action=nullptr;
    bool lobby_report(cst_lobby::View& v){
        char b[cst_lobby::capacity]{};
        return lobby_read&&lobby_read(b,sizeof(b))>0&&cst_lobby::decode(b,v);
    }''')
edit(hook,'        }else if(action==cst_native_ui::Action::CampaignGuard){',
    '''        }else if(action==cst_native_ui::Action::LobbyReady||action==cst_native_ui::Action::LobbyUnready||
                 action==cst_native_ui::Action::LobbyStart||action==cst_native_ui::Action::LobbyReopen){
            const int a=action==cst_native_ui::Action::LobbyReady?1:action==cst_native_ui::Action::LobbyUnready?0:
                action==cst_native_ui::Action::LobbyStart?2:3;
            if(lobby_action&&lobby_action(c.epoch,a))native_notice="Lobby request queued";
            else native_notice="Lobby unavailable, not ready or request pending";
        }else if(action==cst_native_ui::Action::CampaignGuard){''')
edit(hook,'        char campaign_reply[256]{};',
    '''        char lobby_reply[256]{};
        if(lobby_result&&lobby_result(lobby_reply,sizeof(lobby_reply))>0)native_notice=std::string("Server: ")+lobby_reply;
        char campaign_reply[256]{};''')
edit(hook,'        case Page::Display:',
    '''        case Page::Lobby:{
            cst_lobby::View v;
            if(!c.connected||!lobby_report(v)){row("Load a map and connect to refresh lobby");break;}
            if(v.self!=c.self||v.host!=c.host){row("Refreshing lobby");break;}
            row(v.released?"SESSION RELEASED":"WAITING FOR TEAM");
            row("Participants: "+std::to_string(v.members.size())+"/4");
            for(const auto& m:v.members){
                auto name=m.name.size()>20?m.name.substr(0,20):m.name;
                row(name+(m.id==v.host?" [HOST]":"")+(m.id==v.self?" [YOU]":"")+
                    (m.map=="-"?" | Loading":!m.alive?" | Unavailable":m.ready?" | Ready":" | Not ready"));
            }
            row("R: Ready   U: Not ready");
            if(c.self==c.host){
                row(v.can_start()?"Enter: Start session":"Start requires all ready on same map");
                row("G: Reopen lobby / reset readiness");
            }
            row("Coordination only; load saves manually.");
            break;
        }
        case Page::Display:''')
edit(hook,'campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;',
    'lobby_read=nullptr;lobby_result=nullptr;lobby_action=nullptr;campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;')
edit(hook,'        campaign_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_result"));',
    '''        campaign_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_result"));
        lobby_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_lobby_read"));
        lobby_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_lobby_result"));
        lobby_action=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_lobby_action"));''')
edit(hook,'        campaign_report(campaign);','        campaign_report(campaign);\n        cst_lobby::View lobby; lobby_report(lobby);')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_lobby_test tests/lobby_test.cpp)\nadd_test(NAME cooperative_lobby COMMAND cst_lobby_test)\n")
edit("src/cst_server_browser.hpp",'version="0.50.2"','version="0.50.3"')
edit("src/cst_coop_menu.cpp","0.50.2","0.50.3",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.50.2",','row("CLEAR SKY TOGETHER 0.50.3",')
edit(hook,"[CST 0.50.2] frame hook active:","[CST 0.50.3] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.50.2","0.50.3")
old=Path("ci-runtime/CST_0.50.2_README.txt")
new=old.with_name("CST_0.50.3_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.50.2 - Native Server Browser","0.50.3 - Cooperative Lobby",1)+"""

Cooperative Lobby: server-owned readiness and session release, F9 Lobby
tab on the existing joined connection, roster and revision checks.
Coordination after a level is loaded, not a pre-load lobby or shared
world start. Builds only on explicit request. See COOPERATIVE_LOBBY_053.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.50.2","0.50.3")+
    "\n0.50.3: вкладка Lobby в F9, готовность участников и подтверждение старта хостом.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_LOBBY_053.md","ci-runtime/COOPERATIVE_LOBBY_053.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.50.3 Cooperative Lobby overlay applied")
