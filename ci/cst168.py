"""CST 0.16.8: scalable A-Life snapshots and map-wide native NPC reconciliation."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")

# Full replacement transactions remain atomic. Give online entities a 2048
# row / 2 MiB bound, and the zone census an independent 8192 row / 4 MiB bound.
# No change to legacy pose, inventory or story command formats.
edit("src/world_state.hpp","entity_limit=128","entity_limit=2048")
edit("src/world_state.hpp","world_capacity=65536;",
    "world_capacity=2u*1024u*1024u;\ninline constexpr unsigned wire_capacity=4u*1024u*1024u;")
for folder in (Path("engine"),root):
    edit(folder/"cst_world_adapter.hpp","limit=128, capacity=65536","limit=2048, capacity=2u*1024u*1024u")
for folder in (Path("src"),Path("engine"),root):
    edit(folder/"cst_zone_census.hpp","row_limit=128, area_limit=128","row_limit=8192, area_limit=512")
    edit(folder/"cst_zone_census.hpp","capacity=32768","capacity=4u*1024u*1024u")
edit(server,"++count>147","++count>cst::entity_limit+19")
edit(bridge,"++count>147","++count>cst::entity_limit+19")
edit(server,'    if(op=="WPACK") {','    if(op=="WPACK") {\n        if(line.size()>=cst::world_capacity)return "ERR pack_size";')
edit(bridge,"while(reply.size()<cst::world_capacity)","while(reply.size()<cst::wire_capacity)")
edit(bridge,"reply.size()+1>=cst::world_capacity","reply.size()+1>=cst::wire_capacity")
# Longer bulk deadlines only for the world and zone RPCs. The regular player
# poses retain the same 2s limit. This is bounded, not unbounded waiting.
edit(bridge,"auto deadline=Clock::now()+seconds(2); std::string out=cmd+'\\n';",
    '''const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD";
    auto deadline=Clock::now()+seconds(bulk?5:2); std::string out=cmd+'\\n';''')
# The server originally did one recv per character. Preserve pipelined bytes,
# enforce the wire cap on raw bytes, and accept the same CRLF framing.
with Path("src/net.hpp").open("a",encoding="utf-8") as f:
    f.write(r'''
class BufferedLineReader {
    char buffer[16384];
    size_t cursor=0,end=0;
public:
    bool read(Sock fd,std::string& line,size_t limit){
        line.clear();size_t raw=0;
        for(;;){
            if(cursor==end){
                int n=recv(fd,buffer,sizeof(buffer),0);
                if(n<=0)return false;
                cursor=0;end=static_cast<size_t>(n);
            }
            size_t stop=cursor;
            while(stop<end&&buffer[stop]!='\n')++stop;
            const size_t count=stop-cursor;
            if(count>=limit-raw)return false;
            raw+=count;
            for(;cursor<stop;++cursor)if(buffer[cursor]!='\r')line+=buffer[cursor];
            if(cursor<end){++cursor;return true;}
        }
    }
};
''')
edit(server,"while(read_line(fd,line,cst::world_capacity))",
    "BufferedLineReader reader;\n        while(reader.read(fd,line,cst::wire_capacity))")

# Heap-backed buffers: never put multi-megabyte world or zone arrays on
# the Windows render thread's stack.
edit(hook,"char snapshot[cst_adapter::capacity]{};","std::vector<char> snapshot(cst_adapter::capacity);",2)
edit(hook,"world_read(snapshot,sizeof(snapshot))","world_read(snapshot.data(),static_cast<unsigned>(snapshot.size()))",2)
edit(hook,"replica.apply(snapshot,map,changes)","replica.apply(snapshot.data(),map,changes)")
edit(hook,"std::strchr(snapshot,'|')","std::strchr(snapshot.data(),'|')")
edit(hook,'Msg("[CST] %s",snapshot);','Msg("[CST] %s",snapshot.data());')
edit(hook,"char buf[cst_zone::capacity]{};","std::vector<char> buf(cst_zone::capacity);")
edit(hook,"zone_read(buf,sizeof(buf))<=0||!cst_zone::parse(buf,snapshot)",
    "zone_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!cst_zone::parse(buf.data(),snapshot)")

# A reusable indexed identity key is equivalent to the previous exact matching
# predicates; group participates only in position matching. Count every
# candidate, including dead ones. Never use a runtime ID as identity.
for folder in (Path("engine"),root):
    p=folder/"cst_native_npc.hpp"
    edit(p,"struct Match {unsigned host_id=0,local_id=0;};",'''inline std::string identity_key(const Entity& e,bool group){
    const auto& d=e.detail;
    if(!d.present||d.section=="-"||d.model=="-"||(!d.story&&d.name=="-"))return {};
    return e.level+"|"+e.kind+"|"+d.section+"|"+d.model+"|"+
        (d.story?"s:"+std::to_string(d.story):"n:"+d.name)+(group?"|"+e.group:"");
}
struct Match {unsigned host_id=0,local_id=0;};
struct IdentityIndex {
    struct Entry {unsigned count=0;const Entity* entity=nullptr;};
    std::map<std::string,Entry> rows;
    void add(const Entity& e,bool group){
        auto key=identity_key(e,group);if(key.empty())return;
        auto& entry=rows[key];++entry.count;entry.entity=&e;
    }
    const Entity* unique(const std::string& key)const{
        auto it=rows.find(key);
        return it!=rows.end()&&it->second.count==1?it->second.entity:nullptr;
    }
};''')
    s=p.read_text(encoding="utf-8");a=s.index("inline std::vector<Match> match(");b=s.index("struct Gate {",a)
    s=s[:a]+'''inline std::vector<Match> match(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local) {
    IdentityIndex hosts,guests;
    for(const auto& row:remote)hosts.add(row.second,true);
    for(const auto& e:local)guests.add(e,true);
    std::vector<Match> out;out.reserve(remote.size());
    for(const auto& row:remote){
        const auto& h=row.second;const auto key=identity_key(h,true);
        const auto* l=guests.unique(key);
        if(h.alive&&hosts.unique(key)==&h&&l&&l->alive&&l->id&&identity(h,*l))
            out.push_back({row.first,l->id});
    }
    return out;
}
'''+s[b:];p.write_text(s,encoding="utf-8")
    # Use the actual path manager to approach a stationary or moving host
    # position. Do not teleport over long distances.
    edit(p,"host.detail.speed < .15f || !cst_adapter::valid(local)",
        "!cst_adapter::valid(local)")
    edit(p,"d2>36.f && d2<=900.f","d2>36.f && d2<=6400.f")
    p=folder/"cst_alife_expansion.hpp"
    s=p.read_text(encoding="utf-8");a=s.index("inline std::vector<Match> matches(");b=s.index("// Script movement",a)
    s=s[:a]+'''inline std::vector<Match> matches(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local){
    cst_native::IdentityIndex hosts,guests;
    for(const auto& row:remote)hosts.add(row.second,false);
    for(const auto& e:local)guests.add(e,false);
    std::vector<Match> out;out.reserve(remote.size());
    for(const auto& row:remote){
        const auto& h=row.second;const auto key=cst_native::identity_key(h,false);
        const auto* l=guests.unique(key);
        if(h.detail.extended&&hosts.unique(key)==&h&&l&&l->id&&identity(h,*l))
            out.push_back({row.first,l->id});
    }
    return out;
}
'''+s[b:];p.write_text(s,encoding="utf-8")

# Map-wide already-loaded NPCs, not just those near the guest. Retain player
# clearance, script/dialog checks, graph accessibility and bounded steps.
edit(hook,"npc->Position().distance_to_sqr(player)>70.f*70.f||target.distance_to_sqr(player)<2.25f",
    "target.distance_to_sqr(player)<2.25f")
edit(hook,"npc->Position().distance_to_sqr(actor.Position())<=4900.f &&\n                    goal.distance_to_sqr(actor.Position())>2.25f",
    "goal.distance_to_sqr(actor.Position())>2.25f")
edit(hook,"            if(npc->Position().distance_to_sqr(actor.Position())>70.f*70.f)continue;\n","")
# Diagnostics must expose coverage, including dead or unmatched records.
edit(hook,'npc_hud=" | A-Life: "+std::to_string(poses.size())+" live / "+std::to_string(matched)+" matched";',
    '''npc_hud=" | A-Life: "+std::to_string(matched)+"/"+std::to_string(replica.records.size())+" matched";
            npc_hud+=" | loaded "+std::to_string(npc_local.size());''')
edit(hook,'zone_hud=" | Zone "+std::to_string(live-online)+" offline / "+std::to_string(squads)+" squads";',
    '''zone_hud=" | Zone "+std::to_string(snapshot.census.rows.size())+"/"+std::to_string(snapshot.census.total)+" registry";
        zone_hud+=" | "+std::to_string(live-online)+" offline / "+std::to_string(squads)+" squads";
        if(!snapshot.census.complete)zone_hud+=" partial";''')

# Avoid O(N*M) preview suppression when actual native NPC mode is selected.
# The render-only fallback remains available as a separate launcher option.
edit(hook,"for(const auto& pose:poses)if(cst_npc::suppressed(pose,npc_local))",
    "if(npc_visuals&&!native_npc)for(const auto& pose:poses)if(cst_npc::suppressed(pose,npc_local))")
edit(hook,'''            for(const auto& entry:replica.records) {
                const auto& remote=entry.second;''',
    '''            std::map<std::string,std::pair<unsigned,const cst_adapter::Entity*>> diagnostic_index;
            auto diag_key=[](const cst_adapter::Entity& e){
                const auto& d=e.detail;
                if(!d.present||d.section=="-"||(!d.story&&d.name=="-"))return std::string{};
                return e.kind+"|"+d.section+"|"+(d.story?"s:"+std::to_string(d.story):"n:"+d.name);
            };
            for(const auto& local:npc_local){
                const auto k=diag_key(local);if(k.empty())continue;
                auto& slot=diagnostic_index[k];++slot.first;slot.second=&local;
            }
            for(const auto& entry:replica.records) {
                const auto& remote=entry.second;''')
edit(hook,'''                for(const auto& local:npc_local)
                    if(local.kind==remote.kind&&cst_detail::same_identity(local.detail,remote.detail)){++count;native=&local;}''',
    '''                auto found=diagnostic_index.find(diag_key(remote));
                if(found!=diagnostic_index.end()){count=found->second.first;native=found->second.second;}''')

# Keep the existing safety restrictions for offline movement. Verify that
# the object really belongs to the source graph bucket before teleport_object
# (the engine's registry removal otherwise asserts).
edit(root/"alife_update_manager.cpp","cst_zone_update(*this,objects());",
    "cst_zone_update(*this,objects(),graph());")
edit(root/"cst_zone_engine.hpp",
    "void cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry)",
    "void cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry,const CALifeGraphRegistry& graph_registry)")
edit(root/"cst_zone_engine.hpp","            if(!adjacent)continue;\n            manager.teleport_object",
    '''            if(!adjacent)continue;
            const auto& buckets=graph_registry.objects();
            if(object->m_tGraphID>=buckets.size()||remote.graph>=buckets.size())continue;
            const auto& source=buckets[object->m_tGraphID].objects().objects();
            const auto& dest=buckets[remote.graph].objects().objects();
            auto member=source.find(object->ID);
            if(member==source.end()||member->second!=object||dest.count(object->ID))continue;
            manager.teleport_object''')

# Update capacity regression boundaries without removing historical tests.
edit("tests/adapter_test.cpp","i<=128","i<=limit")
edit("tests/adapter_test.cpp","e.id=129","e.id=limit+1")
edit("tests/living_test.cpp","i<=128","i<=limit")
edit("tests/living_test.cpp","many.back().id=129","many.back().id=limit+1")
edit("tests/world_test.py","for i in range(1,129):","for i in range(1,2049):")
edit("tests/world_test.py","WENTITY 129 npc marsh none 1 2 3 1","WENTITY 2049 npc marsh none 1 2 3 1")
edit("tests/native_npc_test.cpp","local.x+=40;assert(!follow_goal(local,host));",
    '''local.x+=80;assert(!follow_goal(local,host));
    local.x=host.x+40;host.detail.speed=0.f;assert(follow_goal(local,host));''')
copyfile("ci/alife_scale_test.cpp","tests/alife_scale_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_alife_scale_test tests/alife_scale_test.cpp)\nadd_test(NAME alife_scale COMMAND cst_alife_scale_test)\n")
edit(hook,"[CST 0.16.7] frame hook active:","[CST 0.16.8] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.7","0.16.8")
edit("tests/checkpoint_test.py",'b"0.16.7"','b"0.16.8"')
edit("tests/pose_state_test.py",'"0.16.7"','"0.16.8"')
edit("tests/presence_wire_test.py",'"0.16.7"','"0.16.8"')
p=Path("ci/party_wire_test.py")
Path("tests/party_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.16.7","0.16.8"),encoding="utf-8")
old=Path("ci-runtime/CST_0.16.7_README.txt")
new=old.with_name("CST_0.16.8_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.16.7 - Team status","0.16.8 - A-Life Coverage",1)+"""

A-Life coverage: detailed current-host-map snapshots support up to 2048
loaded NPC/mutant entities; cross-map server registry census up to 8192
entries and 512 map/team aggregates. Atomic snapshots remain bounded;
partial census and ambiguous matches are reported, not invented.
Native position/path/idle/health/busy reconciliation no longer stops at
70m from the guest. Existing movement safety checks remain, longer
divergence uses native navigation, not teleportation. Offline movement
remains restricted to already existing, uniquely matched standalone
offline mutants and now verifies graph registry membership.
No automatic spawn/deletion, resurrection, story mutation or full
cross-map AI ownership. Same starting world is strongly recommended.
Large snapshots can increase latency; test first in backed-up profiles.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.16.7","0.16.8")+
    "\n0.16.8: расширены реестры NPC и мутантов, оптимизирован поиск соответствий. "
    "Коррекция существующих NPC охватывает всю загруженную карту, не только радиус 70 м. "
    "Создание/удаление NPC и полноценная единая A-Life ещё не реализованы.\n",encoding="utf-8")
print("CST 0.16.8 scalable A-Life coverage overlay applied")
