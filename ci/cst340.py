"""CST 0.34.0: native actor incarnation tracking and server-owned connection bindings."""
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
copyfile("ci/cst_actor_registry.hpp","src/cst_actor_registry.hpp")
# Native actor lifetime: each successful spawn gets a new process-local
# incarnation. Destroy clears it; never spawn an extra actor or touch g_actor.
edit(root/"Actor.h","    virtual bool net_Spawn(CSE_Abstract* DC);",
    """private:
    u64 m_cst_incarnation=0;
public:
    u64 cst_incarnation() const { return m_cst_incarnation; }
    virtual bool net_Spawn(CSE_Abstract* DC);""")
edit(root/"Actor_Network.cpp","bool CActor::net_Spawn(CSE_Abstract* DC)\n{",
    """// Native spawn is executed on the level's main object lifecycle thread.
static u64 cst_actor_incarnation_counter=0;
bool CActor::net_Spawn(CSE_Abstract* DC)
{
    m_cst_incarnation=0;""")
edit(root/"Actor_Network.cpp","    return true;\n}\n\nvoid CActor::net_Destroy()",
    """    m_cst_incarnation=++cst_actor_incarnation_counter;
    return true;
}

void CActor::net_Destroy()""")
edit(root/"Actor_Network.cpp","void CActor::net_Destroy()\n{",
    "void CActor::net_Destroy()\n{\n    m_cst_incarnation=0;")
# A new optional ABI and wire verb: keep all old pose calls unchanged.
edit(server,'#include "cst_campaign_catalog.hpp"','#include "cst_campaign_catalog.hpp"\n#include "cst_actor_registry.hpp"')
edit(server,'    cst_catalog::Campaign<cst_persist::Disk> campaign;',
    '    cst_catalog::Campaign<cst_persist::Disk> campaign;\n    cst_actor_registry::Registry actor_registry;')
edit(server,'    const bool presence=op=="POSEPROFILE";',
    '    const bool native_actor=op=="POSEACTOR";\n    const bool presence=op=="POSEPROFILE"||native_actor;')
edit(server,'        if(!end(in)) return "ERR invalid_position";',
    """        unsigned native_id=0;uint64_t incarnation=0;
        if(native_actor&&(!(in>>native_id>>incarnation)||!cst_actor_registry::valid(native_id,incarnation)))
            return "ERR actor_identity";
        if(!end(in)) return "ERR invalid_position";
        if(native_actor&&!world.actor_registry.observe(id,world.campaign.player(id),native_id,incarnation,level,alive))
            return "ERR actor_binding";
        if(!native_actor)world.actor_registry.remove(id);""")
edit(server,'if(op=="HIDE" && end(in)) {','if(op=="HIDE" && end(in)) { world.actor_registry.remove(id);')
edit(server,'world.campaign.leave(id); world.players.erase(id);',
    'world.actor_registry.remove(id); world.campaign.leave(id); world.players.erase(id);')
edit(server,'    if(op=="WORLDBACKEND" && end(in))',
    '''    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();
    if(op=="WORLDBACKEND" && end(in))''')
edit(bridge,'            if(p.rfind("POSEPROFILE ",0)==0)motion=p;',
    '            if(p.rfind("POSEACTOR ",0)==0||p.rfind("POSEPROFILE ",0)==0)motion=p;')
edit(bridge,'command.rfind("POSEPROFILE ",0)==0||',
    'command.rfind("POSEPROFILE ",0)==0||command.rfind("POSEACTOR ",0)==0||')
edit("src/bridge.h",'CST_API void cst_stop();',
    '''CST_API int cst_pose_actor(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write(r'''
int cst_pose_actor(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation){
    try{
        if(stop||!level||!token(level)||!faction||!cst::token(faction)||alive>1||
           native_id>=65535||!incarnation||incarnation>9007199254740991ULL||
           !cst::coord(x)||!cst::coord(y)||!cst::coord(z)||!cst::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEACTOR "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '
            <<motion<<' '<<outfit<<' '<<faction<<' '<<alive<<' '<<native_id<<' '<<incarnation;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}
''')
edit(hook,"using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned);",
    "using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned,unsigned,unsigned long long);")
edit(hook,'GetProcAddress(module,"cst_pose_profile")','GetProcAddress(module,"cst_pose_actor")')
edit(hook,'            tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit,key&&*key?key:"-",actor->g_Alive()?1u:0u);',
    '''            const auto incarnation=actor->cst_incarnation();
            if(incarnation)tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit,
                key&&*key?key:"-",actor->g_Alive()?1u:0u,actor->ID(),incarnation);''')
edit(hook,'row("CLEAR SKY TOGETHER 0.33.0",','row("CLEAR SKY TOGETHER 0.34.0",')
edit(hook,"[CST 0.33.0] frame hook active:","[CST 0.34.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.33.0","0.34.0")
copyfile("ci/actor_registry_test.cpp","tests/actor_registry_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_actor_registry_test tests/actor_registry_test.cpp)\nadd_test(NAME actor_registry COMMAND cst_actor_registry_test)\n")
old=Path("ci-runtime/CST_0.33.0_README.txt")
new=old.with_name("CST_0.34.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.33.0 - Dedicated World","0.34.0 - Native Cooperative",1)+"""

Native Cooperative: actual local CActor spawn incarnation and native ID
are observed via POSEACTOR; the server issues unique logical bindings
scoped to a live connection. Stable campaign participant IDs remain
separate. HIDE, disconnect, map changes and stale samples invalidate or
replace bindings. ACTORREAD is a raw protocol diagnostic, not a game
console command. Old pose ABI remains available. No remote native actor
spawning, control transfer or dedicated world attachment is enabled yet.
See NATIVE_COOPERATIVE_034.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.33.0","0.34.0")+
    "\n0.34.0: реестр наблюдаемых нативных CActor, идентификаторы воплощений и сетевых привязок. "
    "Создание удалённых CActor и выделенный игровой мир ещё не реализованы.\n",encoding="utf-8")
copyfile("ci/NATIVE_COOPERATIVE_034.md","ci-runtime/NATIVE_COOPERATIVE_034.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.34.0 Native Cooperative overlay applied")
