"""CST 0.44.0: server authority scope and versioned host observations."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
copyfile("ci/cst_world_authority.hpp","src/cst_world_authority.hpp")
edit(server,'#include "cst_session.hpp"','#include "cst_session.hpp"\n#include "cst_world_authority.hpp"')
edit(server,'    cst_sync::Session coop;','    cst_sync::Session coop;\n    cst_authority::Scope authority;')
# The comma expression retains the original conditional scope of remove().
for old,new in (
    ("world.coop.remove(id);","world.coop.remove(id),world.authority.remove(id);"),
    ("world.coop.host_changed();","world.coop.host_changed(),world.authority.reset();"),
):
    s=server.read_text(encoding="utf-8")
    if not s.count(old):raise RuntimeError("Missing world lifecycle anchor: "+old)
    server.write_text(s.replace(old,new),encoding="utf-8")
# This handler is after JOIN and inside the existing world mutex.
edit(server,'    if(op=="COOPUPDATE") return world.coop.apply(id,world.host,line,world.players.at(id).level);',
    '''    if(op=="AUTHREAD"||op=="AUTHCOOP"||op=="COOPUPDATE"){
        const auto host_player=world.players.find(world.host);
        const std::string host_map=host_player==world.players.end()?std::string{}:host_player->second.level;
        world.authority.sync(world.host,host_map);
        if(op=="COOPUPDATE")
            return world.authority.apply(world.coop,id,world.host,line,world.players.at(id).level);
        if(op=="AUTHREAD"){
            if(!end(in))return "ERR auth_query";
            std::map<std::string,unsigned> occupied;
            for(const auto& row:world.players)
                if(cst_sync::token(row.second.level)&&row.second.level!="-")++occupied[row.second.level];
            return world.authority.snapshot(world.coop,occupied);
        }
        if(!world.host||id!=world.host)return "ERR host_only";
        std::string a,b,body;uint64_t epoch=0,revision=0;
        if(!(in>>a>>b)||!cst_authority::number(a,epoch)||!cst_authority::number(b,revision)||
           !std::getline(in,body))return "ERR auth_query";
        if(!world.authority.matches(epoch,revision))return "ERR auth_conflict";
        const std::string update="COOPUPDATE"+body;
        cst_sync::Player player;cst_sync::Environment env;bool has=false;
        if(!cst_sync::parse_update(update,player,env,has)||!has)return "ERR invalid_coop";
        return world.authority.apply(world.coop,id,world.host,update,world.players.at(id).level);
    }''')

copyfile("ci/world_authority_test.cpp","tests/world_authority_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_world_authority_test tests/world_authority_test.cpp)\nadd_test(NAME world_authority COMMAND cst_world_authority_test)\n")
edit("src/cst_server_browser.hpp",'version="0.43.0"','version="0.44.0"')
edit("src/cst_coop_menu.cpp","0.43.0","0.44.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.43.0",','row("CLEAR SKY TOGETHER 0.44.0",')
edit(hook,"[CST 0.43.0] frame hook active:","[CST 0.44.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.43.0","0.44.0")
old=Path("ci-runtime/CST_0.43.0_README.txt")
new=old.with_name("CST_0.44.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.43.0 - Native Player Replication","0.44.0 - World Authority",1)+"""

World Authority: server-owned host/map epoch and environment revision,
atomic AUTHREAD, optimistic AUTHCOOP, explicit sample freshness and
occupied-location counts. Legacy host environment writes advance the
same revision. Existing engine correction options and NPC observation
ownership unchanged. No native world migration or gameplay validation.
See WORLD_AUTHORITY_044.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.43.0","0.44.0")+
    "\n0.44.0: серверная эпоха полномочий, ревизия окружения, проверка конфликтов и снимок занятых локаций.\n",encoding="utf-8")
copyfile("ci/WORLD_AUTHORITY_044.md","ci-runtime/WORLD_AUTHORITY_044.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.44.0 World Authority overlay applied")
