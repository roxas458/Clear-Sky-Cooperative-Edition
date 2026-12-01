"""Install group travel into the generated CST and pinned OpenXRay sources."""
from pathlib import Path
from shutil import copyfile

engine = Path("upstream/src/xrGame")
def replace(path, before, after):
    path = Path(path)
    text = path.read_text(encoding="utf-8")
    if text.count(before) != 1:
        raise ValueError(f"{path}: expected one occurrence of {before[:80]}")
    path.write_text(text.replace(before, after), encoding="utf-8")

for filename in ("cst_travel.hpp", "cst_travel_bridge.inc", "cst_travel_api.inc"):
    copyfile(Path("ci") / filename, Path("src") / filename)
copyfile("ci/cst_travel_hook.inc", engine / "cst_travel_hook.inc")
server = Path("src/server.cpp")
replace(server, "struct Player {", '#include "cst_travel.hpp"\nstruct Player {')
replace(server, "    cst_story::Store story;", "    cst_story::Store story;\n    cst_travel::Council travel;")
replace(server, "world.inventory.join(id);", "world.travel.changed(id); world.inventory.join(id);")
replace(server, "if(p.level!=level) {world.story", "if(p.level!=level) {world.travel.changed(id);world.story")
replace(server, 'if(op=="HIDE" && end(in)) {', 'if(op=="HIDE" && end(in)) { if(!world.players.at(id).level.empty())world.travel.changed(id);')
replace(server, '    if(op=="ZONEREAD"', '    if(op=="TRAVEL") return world.travel.process(id,world.host,world.players,in);\n    if(op=="ZONEREAD"')
replace(server, "if(id){world.inventory.leave(id);", "if(id){world.travel.leave(id);world.inventory.leave(id);")

bridge = Path("src/bridge.cpp")
replace(bridge, "void reset_world(const char* reason) {", "void reset_travel();\nvoid reset_world(const char* reason) {reset_travel();")
replace(bridge, "        hide_pending=true;", "        hide_pending=true;\n        reset_travel();")
replace(bridge, "void session(std::string ip,", '#include "cst_travel_bridge.inc"\nvoid reset_travel(){travel.reset();}\nvoid session(std::string ip,')
replace(bridge, "            if(Clock::now()>=next_zone){", '''            if(!exchange_travel(s.fd)){report("ERROR travel");return;}
            if(Clock::now()>=next_zone){''')
with bridge.open("a", encoding="utf-8") as file:
    file.write('\n#include "cst_travel_api.inc"\n')
replace("src/bridge.h", "CST_API void cst_stop();", """CST_API int cst_travel_begin(const char* route);
CST_API void cst_travel_cancel();
CST_API int cst_travel_status(char* output, unsigned capacity);
CST_API void cst_stop();""")

hook = engine / "cst_engine_hook.hpp"
replace(hook, '#include "cst_zone_mailbox.hpp"', '''#include "cst_zone_mailbox.hpp"
#include "level_changer.h"
#include "ai_space.h"
#include "xrAICore/Navigation/game_graph.h"
extern xr_vector<CLevelChanger*> g_lchangers;''')
replace(hook, "    HMODULE module=nullptr;", '    HMODULE module=nullptr;\n#include "cst_travel_hook.inc"')
replace(hook, "    void before_quick_load() {", "    void before_quick_load() {\n        end_travel();")
replace(hook, "    void shutdown() {", """    void shutdown() {
        end_travel();
        travel_enabled=false;
        travel_begin=nullptr; travel_status=nullptr; travel_cancel=nullptr;""")
replace(hook, "        attempted=true;", '        attempted=true;\n        travel_enabled=env("CST_PARTY_TRAVEL")=="1";')
replace(hook, '        clear=reinterpret_cast<Clear>', '''        travel_begin=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_travel_begin"));
        travel_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_travel_status"));
        travel_cancel=reinterpret_cast<Stop>(GetProcAddress(module,"cst_travel_cancel"));
        clear=reinterpret_cast<Clear>''')
replace(hook, "if(gate!=0) {hud_text.clear();", "if(gate!=0) {end_travel();hud_text.clear();")
replace(hook, "        zone_frame(map.c_str(),now);", "        zone_frame(map.c_str(),now);\n        travel_frame(level,*actor);")
replace(hook, "+story_hud+zone_hud;", "+story_hud+zone_hud+travel_hud;")
with (engine / "Level.cpp").open("a", encoding="utf-8") as file:
    file.write("""
bool cst_offer_exit(u16 graph, u32 node, const Fvector& dest) {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    return cst_engine::hook.offer_travel(graph,node,dest);
#else
    return false;
#endif
}
bool cst_waiting_at_exit(u16 graph, u32 node, const Fvector& dest) {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(cst_engine::hook.travel_waiting) {
        auto* gate=smart_cast<CLevelChanger*>(Level().Objects.net_Find(cst_engine::hook.travel_gate));
        return gate && gate->cst_destination(graph,node,dest);
    }
#endif
    return false;
}
""")
replace(engine / "level_changer.h", "    virtual ~CLevelChanger();", """    virtual ~CLevelChanger();
    bool cst_destination(u16 graph, u32 node, const Fvector& dest) const {
        return graph==m_game_vertex_id && node==m_level_vertex_id && m_position.similar(dest);
    }
    void cst_cross();""")
changer = engine / "level_changer.cpp"
decl = 'bool cst_offer_exit(u16 graph, u32 node, const Fvector& dest);'
replace(changer, "xr_vector<CLevelChanger*> g_lchangers;", decl + "\nxr_vector<CLevelChanger*> g_lchangers;")
start = changer.read_text(encoding="utf-8")
body = start.split('            NET_Packet p;\n',1)[1].split('            Level().Send(p, net_flags(TRUE));',1)[0]
original_packet = "            NET_Packet p;\n" + body + "            Level().Send(p, net_flags(TRUE));"
replace(changer, original_packet, """            if (!cst_offer_exit(m_game_vertex_id,m_level_vertex_id,m_position))
                cst_cross();""")
with changer.open("a",encoding="utf-8") as file:
    file.write("\nvoid CLevelChanger::cst_cross()\n{\n"+original_packet.replace("            ","    ")+"\n}\n")
ui = engine / "UIGameSP.cpp"
replace(ui, "extern ENGINE_API bool bShowPauseString;", decl+"\nbool cst_waiting_at_exit(u16 graph,u32 node,const Fvector& dest);\nextern ENGINE_API bool bShowPauseString;")
replace(ui, "    if (TopInputReceiver() != UIChangeLevelWnd)", "    if (cst_waiting_at_exit(game_vert_id,level_vert_id,pos)) return;\n    if (TopInputReceiver() != UIChangeLevelWnd)")
replace(ui, "void CChangeLevelWnd::OnOk()\n{\n    HideDialog();", """void CChangeLevelWnd::OnOk()
{
    HideDialog();
    if (!m_b_allow_change_level || cst_offer_exit(m_game_vertex_id,m_level_vertex_id,m_position)) return;""")

launcher = "src/cst_launcher.cpp"
replace(launcher, "        for(int i=2;i<argc;++i)", "        bool party_travel=false;\n        for(int i=2;i<argc;++i)")
replace(launcher, '            if(arg==L"--local")', '            if(arg==L"--party-travel") party_travel=true;\n            else if(arg==L"--local")')
replace(launcher, "        if(!single){", '        if(!single){\n        setvar(L"CST_PARTY_TRAVEL",party_travel?L"1":L"0");')
gui = "src/cst_gui.cpp"
replace(gui, "ZONE, PLAY", "ZONE, PARTY, PLAY")
replace(gui, "busy,zone,play,", "busy,zone,party,play,")
replace(gui, "    if(checked(visual))", '    if(checked(party))s+=L" --party-travel";\n    if(checked(visual))')
replace(gui, "    EnableWindow(visual,multi);", "    EnableWindow(visual,multi); EnableWindow(party,multi);")
replace(gui, 'L"Local test options"', 'L"Co-op options"')
replace(gui, "15,185,522,417", "15,185,522,449")
replace(gui, "        set(visual,true);", '''        party=control(L"BUTTON",L"Travel together at level exits",BS_AUTOCHECKBOX|WS_TABSTOP,30,592,485,26,PARTY);
        set(party,true);
        set(visual,true);''')
for old, new in (("22,617","22,649"), ("280,617","280,649"), ("22,669","22,701"), ("22,713","22,745"), ("570,822","570,854")):
    replace(gui,old,new)

for path in ("CMakeLists.txt", server, gui, launcher, hook, *[f"tests/{n}_test.py" for n in
        ("session","living_wire","inventory","interactions","story","zone_wire")]):
    replace(path, "0.16.1", "0.16.2")
notes=Path("ci-runtime/CST_0.16.1_README.txt")
notes.rename(notes.with_name("CST_0.16.2_README.txt"))
notes=notes.with_name("CST_0.16.2_README.txt")
replace(notes,"0.16.1 - Stability & Validation","0.16.2 - Party Travel")
with notes.open("a",encoding="utf-8") as file:
    file.write("""
Travel together at level exits: enable this launcher option on all PCs.
Gather at the same enabled exit and accept the native invitation. Silent
level changers register arrival automatically. Stay inside until the group
agrees. Walking away withdraws consent. A vote expires after 45 seconds.
Each game travels with its own native destination and save. Script-directed
transitions still follow the local campaign. Disable the option for
independent travel or sessions with older clients.
""")
quick=Path("ci-runtime/CST_README.txt")
quick.write_text(quick.read_text(encoding="utf-8").replace("0.16.1","0.16.2")+
    "\nДля группового перехода включите Travel together at level exits у всех участников. "
    "Соберитесь в одном выходе и подтвердите переход. Чтобы отменить ожидание, выйдите из зоны перехода.\n",
    encoding="utf-8")
