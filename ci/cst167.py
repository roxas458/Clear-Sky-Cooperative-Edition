"""CST 0.16.7: live team panel and restored session HUD."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f"{path}: expected one anchor {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new,1),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for dst in (root,Path("src")):
    copyfile("ci/cst_party.hpp",dst/"cst_party.hpp")

edit(server,'#include "cst_session.hpp"','#include "cst_session.hpp"\n#include "cst_party.hpp"')
edit(server,'unsigned alive=1; };','unsigned alive=1; cst_sync::Clock::time_point presence_at{}; };')
edit(server,'p.faction=faction;p.alive=alive; if(combined)',
    'p.faction=faction;p.alive=alive;p.presence_at=cst_sync::Clock::now(); if(combined)')
edit(server,'std::string process(unsigned& id, const std::string& line) {','''// Caller holds world.mutex: roster, map and stats are from one consistent view.
std::string party_line(unsigned self) {
    cst_party::Snapshot s;s.self=self;s.host=world.host;
    const auto now=cst_sync::Clock::now();
    for(const auto& row:world.players){
        const auto& p=row.second;
        cst_party::Member m;m.id=row.first;m.name=p.name;m.map="-";m.faction="-";
        if(!p.level.empty()&&now-p.presence_at<=std::chrono::seconds(3)){
            m.map=p.level;m.faction=p.faction;m.x=p.x;m.y=p.y;m.z=p.z;m.alive=p.alive;
            const auto stats=world.coop.players.find(m.id);
            const auto age=world.coop.updated.find(m.id);
            if(stats!=world.coop.players.end()&&age!=world.coop.updated.end()&&
               now-age->second<=std::chrono::seconds(4)&&stats->second.map==m.map){
                m.health=cst_party::percent(stats->second.health);
                m.power=cst_party::percent(stats->second.power);
            }
        }
        s.members.push_back(std::move(m));
    }
    return cst_party::write(s);
}
std::string process(unsigned& id, const std::string& line) {''')
edit(server,'    if(op=="STATE"','    if(op=="STATE"') if False else None
edit(server,'    if(op=="PARTYREAD" && end(in))','    if(op=="PARTYREAD" && end(in))') if False else None
edit(server,'    if(op=="DIAG" && end(in)) {','    if(op=="PARTYREAD" && end(in))return party_line(id);\n    if(op=="DIAG" && end(in)) {')

edit(bridge,'#include "cst_session.hpp"','#include "cst_session.hpp"\n#include "cst_party.hpp"')
edit(bridge,'void reset_coop() {reset_inv();','''bool party_enabled=false;
uint64_t party_generation=0;
std::string party_snapshot;
Clock::time_point party_received{};
void reset_party(){party_enabled=false;party_snapshot.clear();party_received={};++party_generation;}
void reset_coop() {reset_party();reset_inv();''')
edit(bridge,'if(current_host!=host) { checkpoint.reset();','if(current_host!=host) { reset_party();checkpoint.reset();')
edit(bridge,'        while(!stop) {','        auto next_party=Clock::now()+milliseconds(300);\n        while(!stop) {')
edit(bridge,'            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(35),[]{return stop.load();});','''            if(Clock::now()>=next_party){
                next_party=Clock::now()+milliseconds(1000);
                bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);
                    enabled=party_enabled&&!hide_pending;generation=party_generation;
                }
                if(enabled){
                    if(!exchange(s.fd,"PARTYREAD",reply)){report("ERROR party read");return;}
                    cst_party::Snapshot snapshot;
                    const bool valid=cst_party::parse(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(party_enabled&&generation==party_generation&&!hide_pending){
                        if(valid&&snapshot.self==current_self&&snapshot.host==current_host){
                            party_snapshot=reply;party_received=Clock::now();
                        }else {party_snapshot.clear();party_received={};}
                    }
                }
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(35),[]{return stop.load();});''')
edit("src/bridge.h",'CST_API void cst_stop();','CST_API int cst_party_read(char* output,unsigned capacity);\nCST_API void cst_stop();')
with bridge.open("a",encoding="utf-8") as f:
    f.write('''
int cst_party_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        std::lock_guard<std::mutex> l(data);
        output[0]=0;
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;
        if(party_snapshot.empty()||Clock::now()-party_received>seconds(3))return 0;
        return copy_world(party_snapshot,output,capacity);
    }catch(...){return -1;}
}
''')

edit(hook,'#include "cst_player_presence.hpp"','#include "cst_player_presence.hpp"\n#include "cst_party.hpp"')
edit(hook,'    void render_labels() {} // native CHUDTarget renders focus-only info','''    Status party_read=nullptr;
    cst_party::Snapshot party_view;
    std::vector<std::string> party_lines;
    std::chrono::steady_clock::time_point next_party{};
    bool party_visible=true;
    void reset_party_view(){party_view={};party_lines.clear();next_party={};}
    void party_frame(CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
        if(!party_read||now<next_party)return;
        next_party=now+std::chrono::milliseconds(250);
        party_lines.clear();
        char buf[cst_party::capacity]{};
        if(!world_role||!world_role()||party_read(buf,sizeof(buf))<=0||
           !cst_party::parse(buf,party_view)){party_view={};return;}
        party_lines.push_back("TEAM "+std::to_string(party_view.members.size())+"/4");
        for(const auto& m:party_view.members){
            if(m.id==party_view.self)continue;
            std::string row=cst_party::display(m,party_view.host);
            if(m.map=="-")row+=" | waiting for map";
            else {
                row+=" | "+m.map;
                if(m.map==map){
                    const auto& p=actor.Position();
                    const float dx=p.x-m.x,dy=p.y-m.y,dz=p.z-m.z;
                    row+=" | "+std::to_string(static_cast<unsigned>(std::sqrt(dx*dx+dy*dy+dz*dz)))+" m";
                }
                if(!m.alive)row+=" | inactive";
                else if(m.health>=0)
                    row+=" | HP "+std::to_string(m.health)+"% | ST "+std::to_string(m.power)+"%";
                else row+=" | stats unavailable";
            }
            party_lines.push_back(std::move(row));
        }
    }
    void party_console(const char* args){
        const std::string cmd=args?args:"";
        if(cmd=="on"){party_visible=true;return;}
        if(cmd=="off"){party_visible=false;return;}
        if(cmd!="list"){Msg("[CST party] list | on | off");return;}
        if(!party_view.self){Msg("[CST party] Waiting for current roster");return;}
        for(const auto& m:party_view.members)
            Msg("[CST party] id=%u name=%s map=%s faction=%s host=%d self=%d hp=%d stamina=%d",
                m.id,m.name.c_str(),m.map.c_str(),m.faction.c_str(),m.id==party_view.host?1:0,
                m.id==party_view.self?1:0,m.health,m.power);
    }
    void render_labels(){
        // Restore the session display removed in 0.16.6. No overhead names.
        if(Device.IsAnselActive||env("CST_HUD")!="1"||
           (hud_text.empty()&&party_lines.empty()))return;
        if(!font){
            if(!pSettings||!pSettings->section_exist("hud_font_medium"))return;
            font.reset(new CGameFont("hud_font_medium"));
        }
        font->SetColor(0xff9ee7ff);
        float y=36.f;
        // Split the old diagnostic summary at its separators, avoiding an
        // unreadably wide single line.
        if(!hud_text.empty()){
            std::string line;
            size_t pos=0;
            while(pos<hud_text.size()){
                const auto sep=hud_text.find(" | ",pos);
                const auto part=hud_text.substr(pos,sep==std::string::npos?sep:sep-pos);
                const auto candidate=line.empty()?part:line+" | "+part;
                if(!line.empty()&&font->SizeOf_(candidate.c_str())>Device.dwWidth*.80f){
                    font->Out(16.f,y,"%s",line.c_str());y+=20.f;line=part;
                }else line=candidate;
                if(sep==std::string::npos)break;
                pos=sep+3;
            }
            if(!line.empty()){font->Out(16.f,y,"%s",line.c_str());y+=24.f;}
        }
        if(party_visible){
            font->SetColor(0xffb7d99b);
            for(const auto& row:party_lines){
                font->Out(16.f,y,"%s",row.c_str());y+=20.f;
            }
        }
        font->OnRender();
    }''')
edit(hook,'void reset_session() {coop_hud.clear();','void reset_session() {reset_party_view();coop_hud.clear();')
edit(hook,'        watching_checkpoint=false; checkpoint_request=nullptr; checkpoint_status=nullptr;','        party_read=nullptr;reset_party_view();\n        watching_checkpoint=false; checkpoint_request=nullptr; checkpoint_status=nullptr;')
edit(hook,'        checkpoint_request=reinterpret_cast<CheckpointRequest>','        party_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_party_read"));\n        checkpoint_request=reinterpret_cast<CheckpointRequest>')
edit(hook,'        checkpoint_frame();','        checkpoint_frame();\n        party_frame(*actor,map.c_str(),now);')
# Reset cached UI on exceptional level frames as well as normal quickloads.
edit(hook,'if(gate!=0) {end_travel();hud_text.clear();','if(gate!=0) {end_travel();reset_party_view();hud_text.clear();')

with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
void cst_party_console(const char* args){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.party_console(args);
#endif
}
''')
con=root/"console_commands.cpp"
edit(con,'void cst_campaign_console(const char* args);','''void cst_party_console(const char* args);
class CCC_CST_Party final : public IConsole_Command {
public:
    explicit CCC_CST_Party(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_party_console(args);}
};
void cst_campaign_console(const char* args);''')
edit(con,'    CMD1(CCC_CST_Campaign,"cst_campaign");','    CMD1(CCC_CST_Campaign,"cst_campaign");\n    CMD1(CCC_CST_Party,"cst_party");')

edit(hook,"[CST 0.16.6] frame hook active:","[CST 0.16.7] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.6","0.16.7")
edit("tests/checkpoint_test.py",'b"0.16.6"','b"0.16.7"')
edit("tests/pose_state_test.py",'"0.16.6"','"0.16.7"')
p=Path("ci/presence_wire_test.py")
Path("tests/presence_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.16.6","0.16.7"),encoding="utf-8")
copyfile("ci/party_test.cpp","tests/party_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_party_test tests/party_test.cpp)\nadd_test(NAME party_roster COMMAND cst_party_test)\n")
old=Path("ci-runtime/CST_0.16.6_README.txt")
new=old.with_name("CST_0.16.7_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.16.6 - Player interaction","0.16.7 - Team status",1)+"""

Team status: the session overlay is restored. The team panel includes all
connected slots (maximum four), host label, map, same-map distance, health
and stamina as reported by each local game. Missing statistics remain
unavailable, not zero; stale map/position is shown as waiting for map.
This is read-only status, not shared health or authoritative gameplay.
cst_party list prints the current roster, on/off controls just the panel.
No additional launcher settings required. Native crosshair identity and
player movement blocking remain from 0.16.6.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.16.6","0.16.7")+
    "\n0.16.7: панель команды показывает игроков, роль хоста, локацию, расстояние, здоровье и выносливость. "
    "Команды cst_party list / on / off. Данные информационные; здоровье игроков не объединяется.\n",encoding="utf-8")
print("CST 0.16.7 team roster and restored HUD overlay applied")
