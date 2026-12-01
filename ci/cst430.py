"""CST 0.43.0: atomic native-identity/pose replication to existing presentation proxies."""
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
remote=Path("src/remote_players.hpp")
# A versioned opt-in command preserves the legacy state and ABI.
# The same world lock covers both pose acceptance and snapshot construction.
edit(server,'std::string state_line(bool detailed,bool presence=false)',
    'std::string state_line(bool detailed,bool presence=false,bool replica=false)')
edit(server,"if(presence)out<<' '<<p.faction<<' '<<p.alive; }",
    """if(presence)out<<' '<<p.faction<<' '<<p.alive;
        if(replica){
            const auto* binding=world.actor_registry.current(pid);
            const bool fresh=binding&&binding->map==p.level&&binding->alive==p.alive;
            out<<' '<<(fresh?binding->binding:0)<<' '<<(fresh?binding->incarnation:0);
        }
        }""")
edit(server,'    const bool native_actor=op=="POSEACTOR";',
    '    const bool replica_pose=op=="POSEACTOR2";\n    const bool native_actor=op=="POSEACTOR"||replica_pose;')
edit(server,'if(combined)return state_line(true,presence);','if(combined)return state_line(true,presence,replica_pose);')
edit(server,'    if((op=="STATE" || op=="STATE2" || op=="STATE3") && end(in)) return state_line(op!="STATE",op=="STATE3");',
    '''    if(op=="STATE4" && end(in))return state_line(true,true,true);
    if((op=="STATE" || op=="STATE2" || op=="STATE3") && end(in)) return state_line(op!="STATE",op=="STATE3");''')
# Legacy rows have neither field. STATE4 rows carry a binding/incarnation
# pair, both zero for unavailable native observations. Never guess an ID.
edit(remote,'std::string faction="-"; unsigned alive=1; };',
    'std::string faction="-"; unsigned alive=1; uint64_t binding=0,incarnation=0; };')
edit(remote,'inline bool parse(const std::string& line, std::vector<Pose>& output) {',
    '''inline bool replica_number(const std::string& token,uint64_t& value){
    if(token.empty()||token.size()>20||token.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{value=std::stoull(token);return value<=9007199254740991ULL;}catch(...){return false;}
}
inline bool parse(const std::string& line, std::vector<Pose>& output,bool require_replica=false) {''')
edit(remote,'        Pose p{};','        Pose p{};bool has_replica=false;')
edit(remote,'            if(!in.eof()&&(!(in>>p.faction>>p.alive)||!token(p.faction)||p.alive>1||(in>>word)))return false;',
    '''            if(!in.eof()){
                if(!(in>>p.faction>>p.alive)||!token(p.faction)||p.alive>1)return false;
                in>>std::ws;
                if(!in.eof()){
                    std::string binding,incarnation;
                    if(!(in>>binding>>incarnation)||!replica_number(binding,p.binding)||
                       !replica_number(incarnation,p.incarnation)||(!p.binding!=!p.incarnation)||
                       (in>>word))return false;
                    has_replica=true;
                }
            }''')
edit(remote,'        for(const auto& other:result) if(other.id==p.id) return false;',
    '''        if(require_replica&&!has_replica)return false;
        for(const auto& other:result)
            if(other.id==p.id||(p.binding&&other.binding==p.binding))return false;''')
edit(remote,'if(a.name!=b.name||a.level!=b.level||a.outfit!=b.outfit)return false;',
    '''if(a.name!=b.name||a.level!=b.level||a.outfit!=b.outfit||a.alive!=b.alive||
           a.binding!=b.binding||a.incarnation!=b.incarnation)return false;''')
# Keep the mode local to this socket. Reconnect starts a new stream.
edit(bridge,'        while(!stop) {\n            const auto pose_pass=Clock::now();',
    '        bool replica_stream=false;\n        while(!stop) {\n            const auto pose_pass=Clock::now();')
edit(bridge,'            std::string motion="STATE2";',
    '            std::string motion=replica_stream?"STATE4":"STATE2";')
edit(bridge,'            if(p.rfind("POSEACTOR ",0)==0||p.rfind("POSEPROFILE ",0)==0)motion=p;',
    '''            if(p.rfind("POSEACTOR2 ",0)==0){replica_stream=true;motion=p;}
            else if(p.rfind("POSEACTOR ",0)==0||p.rfind("POSEPROFILE ",0)==0){replica_stream=false;motion=p;}''')
edit(bridge,'if(!cst::parse(reply,poses))','if(!cst::parse(reply,poses,replica_stream))')
edit(bridge,'command.rfind("POSEPROFILE ",0)==0||command.rfind("POSEACTOR ",0)==0||',
    'command.rfind("POSEPROFILE ",0)==0||command.rfind("POSEACTOR ",0)==0||command.rfind("POSEACTOR2 ",0)==0||command=="STATE4"||')
# Generate new exports from the verified historical implementations. Do
# not change sizes or signatures of existing exported C ABI functions.
header=Path("src/bridge.h")
s=header.read_text(encoding="utf-8")
a=s.index("struct CstPresence {")
b=s.index("};",a)+2
decl=s[a:b].replace("struct CstPresence","struct CstReplicaPresence").replace(" };"," uint64_t binding,incarnation; };")
if "binding,incarnation" not in decl:raise RuntimeError("Unexpected CstPresence layout")
edit(header,s[a:b],s[a:b]+"\n"+decl)
edit(header,'CST_API void cst_stop();',
    '''CST_API int cst_pose_replica(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation);
CST_API int cst_remote_replicas(const char* level,CstReplicaPresence* output,unsigned capacity);
CST_API void cst_stop();''')
s=bridge.read_text(encoding="utf-8")
def function(name):
    a=s.index("int "+name+"(")
    b=s.index("\n}",a)+2
    return s[a:b]
pose=function("cst_pose_actor").replace("cst_pose_actor(","cst_pose_replica(").replace('"POSEACTOR "','"POSEACTOR2 "')
read=function("cst_remote_presence").replace("cst_remote_presence(","cst_remote_replicas(").replace("CstPresence","CstReplicaPresence").replace("==132","==152")
read=read.replace("unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));",
    '''visible.erase(std::remove_if(visible.begin(),visible.end(),[](const auto& p){
            return !p.binding||!p.incarnation||!p.alive;
        }),visible.end());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));''')
read=read.replace("o.alive=p.alive;","o.alive=p.alive;o.binding=p.binding;o.incarnation=p.incarnation;")
if "p.binding" not in read or "o.binding=p.binding" not in read:raise RuntimeError("Replica ABI generation failed")
with bridge.open("a",encoding="utf-8") as f:f.write("\n"+pose+"\n"+read+"\n")
# Main-thread presentation still uses the original render-only proxies.
# A changed binding invalidates even a failed model attempt. This does
# not create an engine object, replace g_actor or alter script ownership.
edit(hook,'char name[49],faction[49]; std::uint32_t alive; };',
    'char name[49],faction[49]; std::uint32_t alive; std::uint64_t binding,incarnation; };')
edit(hook,'static_assert(sizeof(Remote)==132,"CST presence ABI mismatch");',
    'static_assert(sizeof(Remote)==152,"CST replica ABI mismatch");')
edit(hook,'GetProcAddress(module,"cst_pose_actor")','GetProcAddress(module,"cst_pose_replica")')
edit(hook,'GetProcAddress(module,"cst_remote_presence")','GetProcAddress(module,"cst_remote_replicas")')
edit(hook,'    std::map<unsigned,unsigned> player_failed;',
    '    std::map<unsigned,unsigned> player_failed;\n    std::map<unsigned,std::uint64_t> player_bindings;')
edit(hook,'void clear_players() { proxies.clear(); player_failed.clear(); player_map.clear(); }',
    'void clear_players() { proxies.clear(); player_failed.clear(); player_bindings.clear(); player_map.clear(); }')
edit(hook,'            for(auto it=player_failed.begin();it!=player_failed.end();) {',
    '''            for(auto it=player_bindings.begin();it!=player_bindings.end();){
                bool present=false;
                for(int i=0;i<count;++i)if(peers[i].id==it->first)present=true;
                if(!present)it=player_bindings.erase(it);else ++it;
            }
            for(auto it=player_failed.begin();it!=player_failed.end();) {''')
edit(hook,'                const auto& peer=peers[i];',
    '''                const auto& peer=peers[i];
                auto& binding=player_bindings[peer.id];
                if(binding!=peer.binding){
                    proxies.erase(peer.id);player_failed.erase(peer.id);binding=peer.binding;
                }''')
edit(hook,'} else { proxies.clear(); player_failed.clear(); }',
    '} else { proxies.clear(); player_failed.clear(); player_bindings.clear(); }')
# New tests and release identity.
copyfile("ci/replica_identity_test.cpp","tests/replica_identity_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_replica_identity_test tests/replica_identity_test.cpp)\nadd_test(NAME replica_identity COMMAND cst_replica_identity_test)\n")
edit("src/cst_server_browser.hpp",'version="0.42.1"','version="0.43.0"')
edit("src/cst_coop_menu.cpp","0.42.1","0.43.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.42.1",','row("CLEAR SKY TOGETHER 0.43.0",')
edit(hook,"[CST 0.42.1] frame hook active:","[CST 0.43.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.42.1","0.43.0")
old=Path("ci-runtime/CST_0.42.1_README.txt")
new=old.with_name("CST_0.43.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.42.1 - Build Stabilization","0.43.0 - Native Player Replication",1)+"""

Native Player Replication: atomic POSEACTOR2/STATE4 pose and native
binding observations, a new size-checked replica ABI, identity-aware
buffer reset and proxy lifecycle. Missing or dead actors are not
rendered by the new presentation path. Legacy ABI and state commands
remain available. This is native identity replication, not remote
CActor spawning, authoritative physics or animation-packet replication.
See NATIVE_REPLICATION_043.md. Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.42.1","0.43.0")+
    "\n0.43.0: единый снимок позы и нативной привязки, сброс интерполяции и пересоздание визуальной модели при смене экземпляра. Удалённый CActor ещё не создаётся.\n",encoding="utf-8")
copyfile("ci/NATIVE_REPLICATION_043.md","ci-runtime/NATIVE_REPLICATION_043.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.43.0 Native Player Replication overlay applied")
