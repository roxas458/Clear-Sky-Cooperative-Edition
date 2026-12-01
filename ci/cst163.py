"""Install checkpoint transfer, native AI path goals and the Russian launcher."""
from pathlib import Path
from shutil import copyfile
import runpy

def edit(path, old, new):
    p=Path(path)
    text=p.read_text(encoding="utf-8")
    if text.count(old)!=1:
        raise ValueError(f"{path}: expected exactly one {old[:80]!r}")
    p.write_text(text.replace(old,new,1), encoding="utf-8")

engine=Path("upstream/src/xrGame")
server="src/server.cpp"
bridge="src/bridge.cpp"
hook=engine/"cst_engine_hook.hpp"
for name in ("cst_checkpoint.hpp","cst_checkpoint_bridge.inc","cst_checkpoint_api.inc"):
    copyfile(Path("ci")/name,Path("src")/name)
edit(server,'#include "cst_travel.hpp"','#include "cst_travel.hpp"\n#include "cst_checkpoint.hpp"')
edit(server,"    cst_travel::Council travel;", "    cst_travel::Council travel;\n    cst_checkpoint::Store checkpoint;")
edit(server,'    if(op=="TRAVEL")','    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);\n    if(op=="TRAVEL")')
edit(server,"if(id && world.host==id) {","if(id && world.host==id) {world.checkpoint.reset(); ")
edit(bridge,'#include "net.hpp"','#include "net.hpp"\n#include <filesystem>\n#include <fstream>\n#include "cst_checkpoint.hpp"')
edit(bridge,'#include "cst_travel_bridge.inc"', '#include "cst_travel_bridge.inc"\n#include "cst_checkpoint_bridge.inc"')
edit(bridge,"void reset_travel(){travel.reset();}", "void reset_travel(){travel.reset();checkpoint.reset();}")
edit(bridge,"if(current_host!=host) {", "if(current_host!=host) { checkpoint.reset();")
edit(bridge,"        auto next_world=Clock::now();","        CheckTransfer transfer;\n        auto next_world=Clock::now();")
edit(bridge,"            if(!exchange_travel(s.fd))", """            try {
                if(!transfer.advance(s.fd)){report("ERROR checkpoint transfer");return;}
            } catch(const std::exception&) {transfer.finish("ERR file_access");}
            if(!exchange_travel(s.fd))""")
edit(bridge,'#include "cst_travel_api.inc"','#include "cst_travel_api.inc"\n#include "cst_checkpoint_api.inc"')
edit("src/bridge.h","CST_API void cst_stop();", """CST_API int cst_checkpoint_request(int publish,const char* path);
CST_API int cst_checkpoint_status(char* output,unsigned capacity);
CST_API void cst_stop();""")
edit(hook,'#include "cst_travel_hook.inc"','''#include "cst_travel_hook.inc"
    using CheckpointRequest = int(*)(int,const char*);
    CheckpointRequest checkpoint_request=nullptr;
    Status checkpoint_status=nullptr;
    bool watching_checkpoint=false;
    void campaign_command(const char* args) {
        if(!checkpoint_request||!checkpoint_status){Msg("[CST campaign] Connect to a CST session.");return;}
        std::string cmd=args?args:"";
        if(cmd=="status"){
            char result[160]{};
            checkpoint_status(result,sizeof(result)); Msg("[CST campaign] %s",result);return;
        }
        const bool publish=cmd.rfind("publish ",0)==0;
        if(!publish&&cmd!="fetch"){Msg("[CST campaign] publish <save name> | fetch | status");return;}
        std::string name=publish?cmd.substr(8):"";
        if(publish&&(name.empty()||name.size()>64||name.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")!=std::string::npos)){
            Msg("[CST campaign] Use a short save name with Latin letters, digits, spaces, - or _.");return;
        }
        string_path path;
        FS.update_path(path,"$game_saves$",publish?(name+".sav").c_str():"");
        if(checkpoint_request(publish?1:0,path)){
            watching_checkpoint=true;
            Msg("[CST campaign] Transfer queued. Use cst_campaign status for progress.");
        }else Msg("[CST campaign] Only the host publishes. Guests fetch. Finish the current transfer first.");
    }
    void checkpoint_frame() {
        if(!watching_checkpoint||!checkpoint_status)return;
        char result[160]{};
        if(checkpoint_status(result,sizeof(result))<=0||std::strcmp(result,"QUEUED")==0||
            std::strncmp(result,"TRANSFER ",9)==0)return;
        watching_checkpoint=false;
        if(std::strncmp(result,"RECEIVED ",9)==0){
            FS.rescan_path(FS.get_path("$game_saves$")->m_Path,false);
            Msg("[CST campaign] Open Load Game and select %s",result+9);
        }else Msg("[CST campaign] %s",result);
    }''')
edit(hook,"        travel_enabled=false;", "        watching_checkpoint=false; checkpoint_request=nullptr; checkpoint_status=nullptr;\n        travel_enabled=false;")
edit(hook,"        travel_begin=reinterpret_cast",'''        checkpoint_request=reinterpret_cast<CheckpointRequest>(GetProcAddress(module,"cst_checkpoint_request"));
        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));
        travel_begin=reinterpret_cast''')
edit(hook,"        travel_frame(level,*actor);","        travel_frame(level,*actor);\n        checkpoint_frame();")
with (engine/"Level.cpp").open("a", encoding="utf-8") as file:
    file.write("""
void cst_campaign_console(const char* args) {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.campaign_command(args);
#endif
}
""")
con=engine/"console_commands.cpp"
edit(con,"void cst_zone_console(const char* args);", """void cst_campaign_console(const char* args);
class CCC_CST_Campaign final : public IConsole_Command {
public:
    explicit CCC_CST_Campaign(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_campaign_console(args);}
};
void cst_zone_console(const char* args);""")
edit(con,'    CMD1(CCC_CST_Zone, "cst_zone");','    CMD1(CCC_CST_Zone, "cst_zone");\n    CMD1(CCC_CST_Campaign,"cst_campaign");')

copyfile("ci/cst_npc_follow.inc",engine/"cst_npc_follow.inc")
move=engine/"movement_manager.cpp"
edit(engine/"movement_manager.h","    void enable_movement(bool enabled);","""    bool cst_follow(u32 vertex);
    void cst_expire_follow();
private:
    u32 m_cst_vertex=u32(-1), m_cst_local_vertex=u32(-1), m_cst_until=0;
public:
    void enable_movement(bool enabled);""")
edit(move,"    m_path_type = ePathTypeNoPath;","    m_cst_vertex=u32(-1);\n    m_path_type = ePathTypeNoPath;")
edit(move,"    level_path().set_dest_vertex(level_vertex_id);","""    m_cst_local_vertex=level_vertex_id;
    cst_expire_follow();
    level_path().set_dest_vertex(m_cst_vertex!=u32(-1)?m_cst_vertex:level_vertex_id);""")
with move.open("a",encoding="utf-8") as file:
    file.write('\n#include "cst_npc_follow.inc"\n')
edit(engine/"CustomMonster.h","    void cst_clear_leases();","    bool cst_can_follow();\n    void cst_clear_leases();")
edit(engine/"CustomMonster.cpp","void CCustomMonster::cst_clear_leases()", """bool CCustomMonster::cst_can_follow() {
    if(!IsGameTypeSingle() || !g_Alive() || !getEnabled() || GetTmpPreDestroy() || H_Parent() ||
       !m_movement_manager || story_id()!=ALife::_STORY_ID(-1) || GetScriptControl() ||
       animation_movement_controlled() || memory().enemy().selected()) return false;
    auto* owner=smart_cast<CInventoryOwner*>(this);
    return !owner || (!owner->IsTalking() && !owner->IsTrading());
}
void CCustomMonster::cst_clear_leases()""")
for path, sig in [(engine/"CustomMonster.cpp","void CCustomMonster::shedule_Update(u32 DT)"),
                  (engine/"ai/stalker/ai_stalker.cpp","void CAI_Stalker::shedule_Update(u32 DT)")]:
    edit(path,sig+"\n{",sig+"\n{\n    if(g_Alive()) movement().cst_expire_follow();")

policy="""inline bool follow_goal(const Entity& local,const Entity& host) {
    if (!identity(local,host) || !local.alive || !host.alive || !local.detail.extended ||
        !host.detail.extended || host.detail.story || local.detail.flags || host.detail.flags ||
        host.detail.speed < .15f || !cst_adapter::valid(local) || !cst_adapter::valid(host)) return false;
    const float dx=local.x-host.x, dy=local.y-host.y, dz=local.z-host.z;
    const float d2=dx*dx+dy*dy+dz*dz;
    return d2>36.f && d2<=900.f && std::abs(dy)<=3.f;
}
"""
for path in [engine/"cst_native_npc.hpp",Path("engine/cst_native_npc.hpp")]:
    edit(path,"struct Step {",policy+"struct Step {")
edit(hook, '#include "level_changer.h"','#include "level_changer.h"\n#include "xrAICore/Navigation/level_graph.h"')
edit(hook,"        for(const auto& match:matches){","        unsigned routed=0, outside=0, close=0;\n        for(const auto& match:matches){")
edit(hook,"            if(!cst_native::step(here,host,step))continue;", """            if(!cst_native::step(here,host,step)){
                const float distance=cst_npc::distance(here,host);
                if(distance<.45f){++close;continue;}
                Fvector goal;goal.set(host.x,host.y,host.z);
                if(cst_native::follow_goal(here,host) && ai().get_level_graph() &&
                    npc->Position().distance_to_sqr(actor.Position())<=4900.f &&
                    goal.distance_to_sqr(actor.Position())>2.25f && npc->cst_can_follow()){
                    const auto& graph=ai().level_graph();
                    auto vertex=graph.vertex_id(goal);
                    if(graph.valid_vertex_id(vertex) && graph.inside(vertex,goal) && npc->movement().cst_follow(vertex)){
                        ++routed;continue;
                    }
                }
                ++outside;continue;
            }""")
edit(hook,'matched=%u corrected=%u skipped=%u",','matched=%u corrected=%u skipped=%u routed=%u close=%u outside=%u",')
edit(hook,"native_matched,native_applied,native_skipped);","native_matched,native_applied,native_skipped,routed,close,outside);")
edit("tests/native_npc_test.cpp","    Gate gate;", """    host.detail.extended=true;host.detail.speed=1.f;local=host;local.x+=12.f;
    assert(follow_goal(local,host));local.detail.flags=4;assert(!follow_goal(local,host));
    local.detail.flags=0;host.detail.story=1;assert(!follow_goal(local,host));
    host.detail.story=0;local.y+=4;assert(!follow_goal(local,host));
    local.y=host.y;local.x+=40;assert(!follow_goal(local,host));
    Gate gate;""")
runpy.run_path("ci/launcher_ru.py")
gui="src/cst_gui.cpp"
worker="src/cst_launcher.cpp"
edit(worker,"#include <filesystem>","#include <filesystem>\n#include <fcntl.h>\n#include <io.h>")
edit(worker,"        if(argc<2)", "        SetConsoleOutputCP(CP_UTF8);\n        _setmode(_fileno(stdout),_O_U8TEXT);\n        if(argc<2)")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as file:
    file.write("\nif(MSVC)\n  target_compile_options(cst_gui PRIVATE /utf-8)\n  target_compile_options(cst_launcher PRIVATE /utf-8)\nendif()\n")
# Keep the entire window inside a typical 768-pixel desktop work area.
for y in range(208,593,32):
    edit(gui,f"30,{y},485,26",f"30,{185+(y-208)//32*23},485,22")
for a,b in [("15,185,522,449","15,161,522,328"),("22,18","22,8"),("22,65","22,47"),("145,60","145,42"),("22,105","22,85"),("145,100","145,80"),("22,143","22,123"),("145,138","145,118"),("22,649","22,500"),("280,649","280,500"),("22,701","22,550"),("22,745,507,60","22,596,507,74"),("570,854","570,722")]:
    # Match the entire coordinate, so 22,65 cannot match 22,649.
    suffix=")" if a=="15,185,522,449" else ","
    edit(gui,a+suffix,b+suffix)
for path in ("CMakeLists.txt", server, gui, worker, hook, *[f"tests/{n}_test.py" for n in
        ("session","living_wire","inventory","interactions","story","zone_wire")]):
    edit(path,"0.16.2","0.16.3")
quick=Path("ci-runtime/CST_README.txt")
quick.write_text(quick.read_text(encoding="utf-8").replace("0.16.2","0.16.3").replace(
    "Local two-player test","«Два игрока на одном компьютере»").replace("PLAY","«Играть»").replace(
    "Single player","«Одиночная игра»").replace("Offline A-Life graph\nmovement","«Перемещения A-Life вне карты»").replace(
    "Travel together at level exits","«Совместный переход между локациями»")+"""
Общая контрольная точка. В игре хоста сделайте именованное сохранение, например
командой save party1. После окончания записи введите cst_campaign publish party1.
Дождитесь PUBLISHED по команде cst_campaign status. Гость в своей сессии
вводит cst_campaign fetch, затем открывает «Загрузить игру» и выбирает
новый файл cst_team_… . Это копия мира и персонажа хоста на момент записи.
Оба игрока могут загрузить эту точку для общего старта. Последующие действия
выполняются в отдельных экземплярах игры. При выходе хоста потребуется
опубликовать точку снова. Максимальный размер файла — 16 МиБ.
""",encoding="utf-8")
notes=Path("ci-runtime/CST_0.16.2_README.txt")
out=notes.with_name("CST_0.16.3_README.txt")
out.write_text(notes.read_text(encoding="utf-8").replace("0.16.2 - Party Travel","0.16.3 - Campaign Checkpoints")+
    "\nUse cst_campaign publish <save>, fetch, or status. A guest receives a new native save and chooses when to load it. "
    "Matching non-story NPCs already using local level paths can follow fresh host navigation goals for 1.5 seconds.\n",encoding="utf-8")
notes.unlink()
