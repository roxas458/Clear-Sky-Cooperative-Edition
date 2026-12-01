"""CST 0.41.0: optional private access policy and administrative controls."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_admin.hpp","src/cst_admin.hpp")
copyfile("ci/admin_test.cpp","tests/admin_test.cpp")
edit(server,'static cst_scale::Metrics cst_transport_metrics;',
    '''static cst_scale::Metrics cst_transport_metrics;
#include "cst_admin.hpp"
static cst_admin::Gate cst_access;
static cst_admin::SocketSlots cst_socket_slots;''')
edit(server,'    cst_scale::Connection measured_connection(cst_transport_metrics);',
    '''    cst_admin::Lease socket_lease(cst_socket_slots);
    if(!socket_lease.acquired)return;
    cst_scale::Connection measured_connection(cst_transport_metrics);
    std::string verified_name;unsigned auth_failures=0;''')
edit(server,'            if(id&&line=="NETCAPS"){',
    '''            bool disconnect_after_reply=false;
            std::istringstream access_request(line);std::string access_verb;
            access_request>>access_verb;
            if(id&&cst_access.denied(id)){reply="ERR access_revoked";disconnect_after_reply=true;}
            else if(access_verb=="AUTH"){
                std::string name,token,extra;
                verified_name.clear();
                if(id||!(access_request>>name>>token)||(access_request>>extra)||
                    !cst_access.auth(name,token)){
                    reply="ERR access_denied";
                    disconnect_after_reply=++auth_failures>=3||id!=0;
                }else{verified_name=name;reply="OK AUTH";}
            }else if(access_verb=="ADMIN"){
                reply=cst_access.command(id,verified_name,access_request);
            }else if(access_verb=="JOIN"&&cst_access.enabled()){
                std::string name,extra;
                if(id||!(access_request>>name)||(access_request>>extra)||
                    !cst_access.permits(verified_name,name)){
                    reply="ERR access_denied";disconnect_after_reply=++auth_failures>=3;
                }else{
                    reply=process(id,line);
                    if(id&&reply.rfind("OK JOIN ",0)==0)cst_access.enter(id,name);
                }
            }else if(id&&line=="NETCAPS"){''')
edit(server,'            if(!delivered)break;','            if(!delivered||disconnect_after_reply)break;')
edit(server,'world.actor_registry.remove(id); world.campaign.leave(id); world.players.erase(id);',
    'cst_access.leave(id); world.actor_registry.remove(id); world.campaign.leave(id); world.players.erase(id);')
# Policy loaded before the listener is created. No secrets in command line/logs.
edit(server,'        if(legacy_persistent||named_campaign){',
    '''        const auto access_file=std::filesystem::path("cst_access.local");
        if(std::filesystem::exists(access_file)){
            if(!std::filesystem::is_regular_file(access_file)||std::filesystem::file_size(access_file)>65536)
                throw std::runtime_error("Invalid private access policy file");
            std::ifstream input(access_file);cst_admin::Accounts accounts;
            if(!input||!cst_admin::parse(input,accounts)||
                (!designated_host.empty()&&!accounts.count(designated_host)))
                throw std::runtime_error("Invalid private access policy or missing fixed host");
            cst_access.configure(std::move(accounts));
            std::cout<<"Private access policy enabled (unencrypted; trusted network only)"<<std::endl;
        }
        if(legacy_persistent||named_campaign){''')
# Opt-in client handshake through existing exchange path. No token in the
# JOIN name, command line, status, or log. A failed AUTH never falls back.
edit("src/bridge.cpp",'    const int index=net_negotiated?cst_netopt::index(command):-1;',
    '''    if(command.rfind("JOIN ",0)==0){
        const char* access=std::getenv("CST_ACCESS_TOKEN");
        if(access&&*access){
            std::string token(access);
            if(token.size()!=64||token.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
            std::string auth_reply;
            if(!exchange_raw(s,"AUTH "+command.substr(5)+" "+token,auth_reply)||auth_reply!="OK AUTH")return false;
        }
    }
    const int index=net_negotiated?cst_netopt::index(command):-1;''')
edit("src/cst_server_browser.hpp",'version="0.40.0"','version="0.41.0"')
edit("src/cst_coop_menu.cpp","0.40.0","0.41.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.40.0",','row("CLEAR SKY TOGETHER 0.41.0",')
edit(hook,"[CST 0.40.0] frame hook active:","[CST 0.41.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.40.0","0.41.0")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_admin_test tests/admin_test.cpp)\nadd_test(NAME admin_policy COMMAND cst_admin_test)\n")
old=Path("ci-runtime/CST_0.40.0_README.txt")
new=old.with_name("CST_0.41.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.40.0 - Large Scale Multiplayer","0.41.0 - Server Administration",1)+"""

Server Administration: optional private cst_access.local policy, unique
per-name tokens, admin/player roles, in-memory block/unblock and kick
revocation, bounded event history and 48 admitted socket handlers.
Client AUTH uses CST_ACCESS_TOKEN inherited by the bridge. Credentials
are unencrypted on the wire and stored locally in the policy file;
do not expose publicly. A separate loopback-only administrator console can manage the server without
occupying a player slot. No game UI yet.
Revoked clients disconnect on their next request. Blocks reset on
restart; edit the local allowlist while the server is stopped for
persistent exclusion. See SERVER_ADMIN_041.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.40.0","0.41.0")+
    "\n0.41.0: закрытая политика доступа, роли, блокировка и журнал событий, "
    "лимит обработчиков соединений. Только доверенная сеть; сборка вручную.\n",encoding="utf-8")
copyfile("ci/cst_access_setup.py","ci-runtime/cst_access_setup.py")
copyfile("ci/cst_admin_console.py","ci-runtime/cst_admin_console.py")
copyfile("ci/SERVER_ADMIN_041.md","ci-runtime/SERVER_ADMIN_041.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.41.0 Server Administration overlay applied")
