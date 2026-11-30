"""CST 0.12.0: detailed A-Life snapshots and duplicate-aware visual previews."""
from pathlib import Path
import shutil

def edit(path, replacements):
    p=Path(path)
    s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: expected one anchor, found {s.count(old)}: {old[:100]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

root=Path("upstream/src/xrGame")
for path in [Path("src"),Path("engine"),root]:
    shutil.copyfile("ci/cst_npc_detail.hpp",path/"cst_npc_detail.hpp")
edit("CMakeLists.txt",[("VERSION 0.11.0","VERSION 0.12.0")])
edit("src/world_state.hpp",[
    ("#include <locale>","#include <locale>\n#include <chrono>\n#include \"cst_npc_detail.hpp\""),
    ("world_capacity=32768","world_capacity=65536"),
    ("unsigned alive=1;};","unsigned alive=1; cst_detail::Detail detail{};};"),
    ("    uint64_t serial=0;","    uint64_t serial=0;\n    std::chrono::steady_clock::time_point committed_at{};\n    bool expired() const {return live.owner && std::chrono::steady_clock::now()-committed_at>std::chrono::seconds(5);}"),
    ("if(op==\"WORLD\" && world_end(in)) {","if(op==\"WORLD\" && world_end(in)) {\n            if(expired()) host_changed();"),
    ("""for(const auto& [key,e]:live.entities) out<<" | E "<<key<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive;""",
     """for(const auto& [key,e]:live.entities) {out<<" | E "<<key<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive; cst_detail::write(out,e.detail);}"""),
    ("!world_end(in)||!e.id||e.id>1000000000","!cst_detail::read(in,e.detail)||!e.id||e.id>1000000000"),
    ("live=std::move(staged);staged={};","live=std::move(staged);committed_at=std::chrono::steady_clock::now();staged={};"),
])
edit("src/server.cpp",[
    ("Clear Sky Together 0.11.0 |","Clear Sky Together 0.12.0 |"),
    ("if(p.level!=level) world.coop.remove(id);","if(p.level!=level) {world.coop.remove(id); if(id==world.host&&!p.level.empty())world.alife.host_changed();}"),
    ('if(op=="HIDE" && end(in)) { world.coop.remove(id);','if(op=="HIDE" && end(in)) { if(id==world.host&&!world.players.at(id).level.empty())world.alife.host_changed(); world.coop.remove(id);'),
    ('if(op=="DIAG" && end(in)) {','if(op=="DIAG" && end(in)) {\n        if(world.alife.expired())world.alife.host_changed();'),
    ('world.alife=std::move(candidate); return "OK WPACK";',
     '''// The detailed engine snapshot must belong to the currently published host map.
        // Old diagnostic clients may send legacy rows without a pose.
        for(const auto& row:candidate.live.entities)
            if(row.second.detail.present && row.second.level!=world.players.at(id).level) return "ERR invalid_scope";
        world.alife=std::move(candidate); return "OK WPACK";'''),
])
# The old legacy tests intentionally use small receive buffers and short legacy rows.
# The expanded world capacity only affects actual extended snapshots.
def adapter(path):
    edit(path,[
        ("#include <vector>","#include <vector>\n#include \"cst_npc_detail.hpp\""),
        ("capacity=32768","capacity=65536"),
        ("unsigned alive=1;};","unsigned alive=1; cst_detail::Detail detail{};};"),
        ("e.alive<=1;}","e.alive<=1&&cst_detail::valid(e.detail);}"),
        ("""out<<"WENTITY "<<e.id<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive<<'\\n';""",
         """out<<"WENTITY "<<e.id<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive; cst_detail::write(out,e.detail);out<<'\\n';"""),
        ('out<<"WCOMMIT";return out.str();','out<<"WCOMMIT";auto text=out.str();return text.size()<capacity-8?text:std::string{};'),
        ("!valid(e)||!(row>>std::ws).eof()||++n>limit","!cst_detail::read(row,e.detail)||!valid(e)||++n>limit"),
        ("a.group!=b.group)++changes.updated;","a.group!=b.group||!cst_detail::equal(a.detail,b.detail))++changes.updated;"),
    ])
def tracks(path):
    edit(path,[
        ("Pose p{e,0,0};","Pose p{e,e.detail.present?e.detail.yaw:0.f,0};"),
        ("old->second.to.entity.group==e.group)","old->second.to.entity.group==e.group && (!e.detail.present||cst_detail::same_identity(old->second.to.entity.detail,e.detail)))"),
        ("p.yaw=horizontal>0.05f?std::atan2(dx,dz):prev.yaw;","p.yaw=e.detail.present?e.detail.yaw:(horizontal>0.05f?std::atan2(dx,dz):prev.yaw);"),
        ('''    for(const auto& e:local) if(e.level==p.entity.level &&
        (e.id==p.entity.id || (e.kind==p.entity.kind && distance(e,p.entity)<=3.f))) return true;''',
         '''    for(const auto& e:local) if(e.level==p.entity.level) {
        if(p.entity.detail.present) {
            if(e.kind!=p.entity.kind)continue;
            if(cst_detail::same_identity(e.detail,p.entity.detail))return true;
            if(e.detail.present&&e.detail.section!="-"&&e.detail.section==p.entity.detail.section&&distance(e,p.entity)<=3.f)return true;
        } else if(e.id==p.entity.id||(e.kind==p.entity.kind&&distance(e,p.entity)<=3.f))return true;
    }'''),
    ])
for folder in [Path("engine"),root]:
    adapter(folder/"cst_world_adapter.hpp")
    tracks(folder/"cst_npc_replica.hpp")
hook=root/"cst_engine_hook.hpp"
edit(hook,[
    ("[CST 0.11.0] frame hook active:","[CST 0.12.0] frame hook active:"),
    ("    void move(const Remote& p) {","""    bool creature_cycles(cst_profile::Profile& cfg) {
        if(!renderable.visual)return false;
        auto* anim=renderable.visual->dcast_PKinematicsAnimated();
        if(!anim)return false;
        auto pick=[&](std::initializer_list<const char*> names) {
            for(const auto* name:names)if(anim->ID_Cycle_Safe(name).valid())return std::string(name);
            return std::string{};
        };
        cfg.cycles[0]=pick({"stand_idle_0","stand_idle_1","stand_idle_","idle_0","idle"});
        if(cfg.cycles[0].empty())return false;
        cfg.cycles[1]=pick({"stand_walk_fwd_0","stand_walk_0","walk_fwd_0","walk_0"});
        cfg.cycles[2]=pick({"stand_run_fwd_0","stand_run_0","run_fwd_0","run_0"});
        return true;
    }
    void move(const Remote& p) {"""),
    ("    std::map<unsigned,std::unique_ptr<Proxy>> npc_proxies;","""    std::map<unsigned,cst_profile::Profile> npc_live_profiles;
    std::map<unsigned,std::unique_ptr<Proxy>> npc_proxies;
    std::vector<cst_adapter::Entity> npc_local;
    std::chrono::steady_clock::time_point npc_scan{};
    std::set<unsigned> npc_blocked;
    std::string npc_hud;
    static cst_adapter::Entity describe(CEntityAlive& e,const char* map) {
        const auto& p=e.Position();
        cst_adapter::Entity result{unsigned(e.ID())+1,e.human_being()?"npc":"mutant",map,"team_"+std::to_string(e.g_Team()),p.x,p.y,p.z,e.g_Alive()?1u:0u};
        auto& d=result.detail;d.present=true;
        const auto story=e.story_id();
        if(story!=ALife::_STORY_ID(-1))d.story=uint64_t(story)+1;
        auto section=e.cNameSect(),name=e.cName(),model=e.cNameVisual();
        if(section.c_str()&&cst_detail::token(section.c_str()))d.section=section.c_str();
        if(name.c_str()&&cst_detail::token(name.c_str()))d.name=name.c_str();
        if(model.c_str())d.model=cst_detail::normalize_model(model.c_str());
        const auto& direction=e.XFORM().k;
        d.yaw=std::atan2(direction.x,direction.z);
        if(!std::isfinite(d.yaw))d.yaw=0;
        d.health=normalized(e.conditions().GetHealth());
        return result;
    }"""),
    ("void clear_npc() { npc_proxies.clear(); npc_failed.clear(); npc_tracks.clear(); npc_map.clear(); npc_owner=0; }",
     "void clear_npc() { npc_proxies.clear(); npc_live_profiles.clear(); npc_failed.clear(); npc_tracks.clear(); npc_map.clear(); npc_owner=0; npc_local.clear(); npc_blocked.clear(); npc_scan={}; npc_hud.clear(); }"),
    ("role==2?std::chrono::milliseconds(1000):std::chrono::milliseconds(250)","role==2?std::chrono::milliseconds(500):std::chrono::milliseconds(250)"),
    ('''                const auto& p=e->Position();
                // ID zero is valid in X-Ray; reserve wire ID zero by offsetting all IDs.
                records.push_back({unsigned(e->ID())+1,e->human_being()?"npc":"mutant",map,"team_"+std::to_string(e->g_Team()),p.x,p.y,p.z,e->g_Alive()?1u:0u});''',
     '''                records.push_back(describe(*e,map));'''),
    ('''            auto batch=cst_adapter::capture(map,level.GetGameTime(),std::move(records));''',
     '''            const auto captured=records.size();
            auto batch=cst_adapter::capture(map,level.GetGameTime(),std::move(records));'''),
    ('''else if(world_submit(batch.c_str())) Msg("[CST] local A-Life snapshot queued");''',
     '''else if(world_submit(batch.c_str())) {Msg("[CST] local A-Life snapshot queued");npc_hud=" | A-Life: "+std::to_string(captured);}'''),
    # Preserve host HUD when world_frame clears the old guest replica on every tick.
    ("if(role!=1) {replica.clear(); clear_npc();}","if(role!=1 && (npc_owner||!npc_map.empty())) {replica.clear(); clear_npc();}"),
    ("        if(!npc_visuals) return;\n        if(!world_role || world_role()!=1 || !actor.GetSpatialData().space) {clear_npc();return;}","""        if(!world_role || world_role()!=1) return;
        if(!actor.GetSpatialData().space) {clear_npc();return;}"""),
    ('''        std::vector<cst_adapter::Entity> local;
        if(!poses.empty()) for(u32 i=0;i<level.Objects.o_count();++i) {
            auto* object=level.Objects.o_get_by_iterator(i);
            auto* e=smart_cast<CEntityAlive*>(object);
            if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
            const auto& p=e->Position();
            local.push_back({unsigned(e->ID())+1,e->human_being()?"npc":"mutant",map,"local",p.x,p.y,p.z,e->g_Alive()?1u:0u});
        }
        std::map<unsigned,bool> keep;
        for(const auto& pose:poses) {
            const auto& e=pose.entity;
            if(cst_npc::suppressed(pose,local)) continue;
            const unsigned style=e.kind=="npc"?0u:1u;
            const auto& cfg=npc_profiles[style];
            if(cfg.model.empty() || !FS.exist("$game_meshes$",cfg.model.c_str())) continue;
            keep[e.id]=true;
            auto& proxy=npc_proxies[e.id];
            if(proxy && proxy->outfit!=style) proxy.reset();
            if(!proxy) {
                auto failed=npc_failed.find(e.id);
                if(failed!=npc_failed.end()&&failed->second==style) continue;
                proxy.reset(new Proxy(*actor.GetSpatialData().space,nullptr,cfg,style,animate));
            }
            Remote p{};p.id=e.id;p.x=e.x;p.y=e.y;p.z=e.z;p.yaw=pose.yaw;p.motion=pose.motion;p.outfit=style;
            proxy->move(p);
            if(!proxy->ready()) {npc_failed[e.id]=style;proxy.reset();}
        }''',
     '''        if(now>=npc_scan) {
            npc_scan=now+std::chrono::milliseconds(500);
            npc_local.clear();npc_blocked.clear();
            for(u32 i=0;i<level.Objects.o_count();++i) {
                auto* object=level.Objects.o_get_by_iterator(i);
                auto* e=smart_cast<CEntityAlive*>(object);
                if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
                npc_local.push_back(describe(*e,map));
            }
            unsigned matched=0,ambiguous=0,diverged=0,dead=0,humans=0,mutants=0;
            for(const auto& entry:replica.records) {
                const auto& remote=entry.second;
                if(remote.kind=="npc")++humans;else ++mutants;
                if(!remote.alive)++dead;
                unsigned count=0;const cst_adapter::Entity* native=nullptr;
                for(const auto& local:npc_local)
                    if(local.kind==remote.kind&&cst_detail::same_identity(local.detail,remote.detail)){++count;native=&local;}
                if(count==1) {
                    ++matched;
                    if(native->alive!=remote.alive||cst_npc::distance(*native,remote)>3.f)++diverged;
                } else if(count>1)++ambiguous;
            }
            for(const auto& pose:poses)if(cst_npc::suppressed(pose,npc_local))npc_blocked.insert(pose.entity.id);
            npc_hud=" | A-Life: "+std::to_string(poses.size())+" live / "+std::to_string(matched)+" matched";
            Msg("[CST] Living Zone: host NPCs=%u mutants=%u dead=%u matched=%u ambiguous=%u divergent=%u suppressed=%u",
                humans,mutants,dead,matched,ambiguous,diverged,(unsigned)npc_blocked.size());
        }
        if(!npc_visuals){npc_proxies.clear();npc_live_profiles.clear();return;}
        std::sort(poses.begin(),poses.end(),[&](const auto& a,const auto& b){
            const auto& pos=actor.Position();
            auto dist=[&](const auto& e){const float x=e.x-pos.x,y=e.y-pos.y,z=e.z-pos.z;return x*x+y*y+z*z;};
            return dist(a.entity)<dist(b.entity);
        });
        std::map<unsigned,bool> keep;
        unsigned previews=0;
        for(const auto& pose:poses) {
            const auto& e=pose.entity;
            if(npc_blocked.count(e.id)||!e.detail.present||e.detail.model=="-"||!cst_detail::model_path(e.detail.model))continue;
            const auto& pos=actor.Position();
            const float dx=e.x-pos.x,dy=e.y-pos.y,dz=e.z-pos.z;
            if(dx*dx+dy*dy+dz*dz>70.f*70.f||previews>=24)continue;
            ++previews;
            const unsigned style=e.kind=="npc"?0u:1u;
            auto& cfg=npc_live_profiles[e.id];
            auto& proxy=npc_proxies[e.id];
            if(cfg.model!=e.detail.model || (proxy&&proxy->outfit!=style)) {
                proxy.reset();npc_failed.erase(e.id);cfg={};cfg.model=e.detail.model;
            }
            keep[e.id]=true;
            if(!proxy) {
                if(npc_failed.count(e.id))continue;
                if(!FS.exist("$game_meshes$",cfg.model.c_str())){npc_failed[e.id]=style;continue;}
                proxy.reset(new Proxy(*actor.GetSpatialData().space,nullptr,cfg,style,true,style==0));
                if(style==1&&!proxy->creature_cycles(cfg)){npc_failed[e.id]=style;proxy.reset();continue;}
            }
            Remote p{};p.id=e.id;p.x=e.x;p.y=e.y;p.z=e.z;p.yaw=pose.yaw;p.motion=pose.motion;p.outfit=style;
            proxy->move(p);
            if(!proxy->ready()) {npc_failed[e.id]=style;proxy.reset();}
        }'''),
    ('''        for(auto it=npc_failed.begin();it!=npc_failed.end();) {
            if(!keep.count(it->first)) it=npc_failed.erase(it);else ++it;
        }''',
     '''        for(auto it=npc_failed.begin();it!=npc_failed.end();) {
            if(!keep.count(it->first)) it=npc_failed.erase(it);else ++it;
        }
        for(auto it=npc_live_profiles.begin();it!=npc_live_profiles.end();) {
            if(!keep.count(it->first)) it=npc_live_profiles.erase(it);else ++it;
        }'''),
    ("hud_text+=coop_hud;","hud_text+=coop_hud+npc_hud;"),
])
edit("src/cst_launcher.cpp",[
    ("[CST 0.11.0]","[CST 0.12.0]"),
    ("[--world]","[--world] [--living]"),
    ("world=false;","world=false, living=false;"),
    ('else if(arg==L"--world") world=true;','else if(arg==L"--world") world=true;\n            else if(arg==L"--living") {world=true;living=true;}'),
    ('setvar(L"CST_NPC_VISUALS",L"0");','setvar(L"CST_NPC_VISUALS",living&&!host?L"1":L"0");'),
])
edit("tests/session_test.py",[("Clear Sky Together 0.11.0","Clear Sky Together 0.12.0")])
shutil.copyfile("ci/living_test.cpp","tests/living_test.cpp")
shutil.copyfile("ci/living_wire_test.py","tests/living_wire_test.py")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_living_test tests/living_test.cpp)\nadd_test(NAME living_zone COMMAND cst_living_test)\n")
runtime=Path("ci-runtime")
for role in ("HOST","GUEST"):
    source=(runtime/f"CST_LOCAL_{role}_WORLD.cmd").read_bytes()
    if source.count(b"--world")!=1: raise RuntimeError("local world launcher anchor")
    (runtime/f"CST_LOCAL_{role}_LIVING.cmd").write_bytes(source.replace(b"--world",b"--living"))
readme=runtime/"CST_0.11.0_README.txt"
s=readme.read_text(encoding="utf-8")
s+="\n0.12.0 Living Zone: detailed snapshots for up to 128 online host NPCs/mutants. Captures story ID, section, object name, local asset reference, facing and health. No native object replacement, damage or AI changes. Guest matches existing characters by story ID or section+name, reports divergences, suppresses potential duplicate previews. LIVING launchers enable optional nearby render-only previews (up to 24 within 70m), not interactive actors. WORLD launchers retain read-only diagnostics without NPC previews. Missing assets or unsupported mutant idle cycles are skipped. Host map change, disconnect or expired snapshots invalidate remote state. Faction politics, offline A-Life, corpse persistence and common AI are not synchronized. Back up profiles first; test on the same level. All clients and server must use 0.12.0.\n"
(runtime/"CST_0.12.0_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.12.0 Living Zone overlay applied")
