"""CST 0.61.0: seamless session handoff."""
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
# Join admission is checked while holding world.mutex; a ticket is consumed
# only after the existing persistent roster admits the gameplay connection.
edit(server,'std::string process(unsigned& id, const std::string& line) {',
    'std::string process(unsigned& id, const std::string& line,const std::string& handoff={}) {')
edit(server,'if(world.campaign.enabled()){\n            const auto result=world.campaign.join(world.next,name);',
    '''if(world.campaign.enabled()){
            const auto admission=cst_pre_room.admission(name,handoff);
            if(!admission.empty())return admission;
            const auto result=world.campaign.join(world.next,name);''')
edit(server,'            if(!result.empty())return result;\n        }\n        id=world.next++; world.players.emplace(id,Player{name});',
    '''            if(!result.empty())return result;
            cst_pre_room.consume(name,handoff);
        }else if(!handoff.empty())return "ERR handoff_invalid";
        id=world.next++; world.players.emplace(id,Player{name});''')
edit(server,'    std::string verified_name;unsigned auth_failures=0;',
    '    std::string verified_name,handoff_token,handoff_name;unsigned auth_failures=0;')
edit(server,'access_verb=="PRECOMMIT"||access_verb=="PREABORT"',
    'access_verb=="PRECOMMIT"||access_verb=="PRETICKET"||access_verb=="PREABORT"',2)
edit(server,'                        reply=cst_pre_room.request(pre.id,line);',
    '                        std::lock_guard<std::mutex> lock(world.mutex);\n                        reply=cst_pre_room.request(pre.id,line);')
edit(server,'            }else if(access_verb=="JOIN"&&cst_access.enabled()){',
    '''            }else if(access_verb=="HANDOFF"){
                std::string name,token,extra;
                handoff_token.clear();handoff_name.clear();
                if(id||!(access_request>>name>>token)||(access_request>>extra)||
                   !cst_pre::name_ok(name)||!cst_pre::ticket_ok(token)||!cst_access.permits(verified_name,name))
                    reply="ERR handoff_invalid";
                else{handoff_name=name;handoff_token=token;reply="OK HANDOFF";}
            }else if(access_verb=="JOIN"&&(cst_access.enabled()||!handoff_token.empty())){''')
edit(server,'                    reply=process(id,line);\n                    if(id&&reply.rfind("OK JOIN ",0)==0)cst_access.enter(id,name);',
    '''                    if(!handoff_token.empty()&&handoff_name!=name)reply="ERR handoff_invalid";
                    else reply=process(id,line,handoff_token);
                    handoff_token.clear();handoff_name.clear();
                    if(id&&reply.rfind("OK JOIN ",0)==0)cst_access.enter(id,name);''')
bridge=Path("src/bridge.cpp")
edit(bridge,'thread_local bool net_negotiated=false;',
    'thread_local bool net_negotiated=false;\nstd::atomic<bool> cst_handoff_used{false};')
edit(bridge,'    const int index=net_negotiated?cst_netopt::index(command):-1;',
    '''    if(command.rfind("JOIN ",0)==0&&!cst_handoff_used.load()){
        const char* raw=std::getenv("CST_HANDOFF_TICKET");
        if(raw&&*raw){
            const std::string token(raw);
            if(token.size()!=64||token.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
            std::string accepted;
            if(!exchange_raw(s,"HANDOFF "+command.substr(5)+" "+token,accepted)||accepted!="OK HANDOFF")return false;
        }
    }
    const int index=net_negotiated?cst_netopt::index(command):-1;''')
edit(bridge,'    if(!exchange_raw(s,wire,reply))return false;',
    '''    if(!exchange_raw(s,wire,reply))return false;
    if(command.rfind("JOIN ",0)==0&&reply.rfind("OK JOIN ",0)==0)cst_handoff_used=true;''')
edit("src/cst_server_browser.hpp",'version="0.60.1"','version="0.61.0"')
edit("src/cst_coop_menu.cpp","0.60.1","0.61.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.60.1",','row("CLEAR SKY TOGETHER 0.61.0",')
edit(hook,"[CST 0.60.1] frame hook active:","[CST 0.61.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.60.1","0.61.0")
old=Path("ci-runtime/CST_0.60.1_README.txt")
new=old.with_name("CST_0.61.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.60.1 - Session Stabilization","0.61.0 - Seamless Session",1)+"""

Seamless Session: one-use named admission tickets transfer an approved
lobby participant to the existing isolated game process. Legacy joins
cannot occupy reserved seats. Engine restart remains necessary.
See SEAMLESS_SESSION_0610.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.60.1","0.61.0")+
    "\n0.61.0: одноразовый допуск из лобби в игровой сеанс, резервирование мест и проверка при JOIN.\n",encoding="utf-8")
copyfile("ci/SEAMLESS_SESSION_0610.md","ci-runtime/SEAMLESS_SESSION_0610.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.61.0 Seamless Session overlay applied")
