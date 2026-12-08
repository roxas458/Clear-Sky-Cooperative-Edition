"""CST 0.17.0: integrated lifecycle, locomotion authority, squads and offline routing."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
zone=root/"cst_zone_engine.hpp"
mail=root/"cst_zone_mailbox.hpp"
for folder in (Path("engine"),root):
    copyfile("ci/cst_alife_authority.hpp",folder/"cst_alife_authority.hpp")

# 0.16.9 - confirmed native entity lifecycle. 0.16.12 - exact squad roster.
# Mutations are confined to already registered objects, on the ALife
# scheduler thread; no remote section-driven allocation or blind deletion.
edit(zone,'#include "cst_zone_mailbox.hpp"','#include "cst_zone_mailbox.hpp"\n#include "cst_alife_authority.hpp"')
edit(zone,'    std::map<std::string,std::vector<CSE_ALifeMonsterAbstract*>> candidates;',
    '''    std::map<std::string,std::vector<CSE_ALifeMonsterAbstract*>> candidates;
    std::map<std::string,std::vector<CSE_ALifeOnlineOfflineGroup*>> group_candidates;''')
edit(zone,'++identities[key];if(creature)candidates[key].push_back(creature);',
    '''++identities[key];if(creature)candidates[key].push_back(creature);
        if(group)group_candidates[key].push_back(group);''')
edit(zone,'    static cst_zone::Tracker tracker;',
    '''    static cst_zone::Tracker tracker;
    static cst_authority::History history;
    cst_authority::Report report;''')
edit(zone,'if(generation!=request.gen){tracker.clear();generation=request.gen;}',
    'if(generation!=request.gen){tracker.clear();history.clear();generation=request.gen;}')
edit(zone,'''        auto confirmed=tracker.confirmed(request.remote);
        std::map<std::string,cst_zone::Row> locals;''',
    '''        auto confirmed=tracker.confirmed(request.remote);
        // Only a contiguous pair of COMPLETE host snapshots may authorize a
        // lifecycle change. Partial/gapped snapshots establish a new baseline.
        const bool observed=history.observe(request.remote);
        report=cst_authority::compare(census,request.remote.census,history);
        if(observed&&report.complete&&request.remote.census.scope==request.map&&graph_registry.actor()){
            cst_authority::Index here(census.rows),host(request.remote.census.rows);
            const auto& buckets=graph_registry.objects();
            const auto& actor_position=graph_registry.actor()->o_Position;
            auto in_bucket=[&](CSE_ALifeDynamicObject* object){
                if(object->m_tGraphID>=buckets.size())return false;
                const auto& objects=buckets[object->m_tGraphID].objects().objects();
                auto i=objects.find(object->ID);
                return i!=objects.end()&&i->second==object;
            };
            for(const auto& key:history.confirmed){
                if(report.switched>=4||!cst_zone::mailbox.still_current(request))break;
                const auto* l=here.find(key);const auto* h=host.find(key);
                if(!l||!h||!cst_authority::switch_candidate(*l,*h,request.map))continue;
                if(l->kind=="mutant"&&l->squad=="-"&&l->site=="-"){
                    auto it=candidates.find(key);
                    if(it==candidates.end()||it->second.size()!=1)continue;
                    auto* object=it->second.front();
                    if(!object||!smart_cast<CSE_ALifeMonsterBase*>(object)||
                       object->m_story_id!=ALife::_STORY_ID(-1)||!object->g_Alive()||
                       object->ID_Parent!=ALife::_OBJECT_ID(-1)||!object->children.empty()||
                       object->m_group_id!=ALife::_OBJECT_ID(-1)||
                       object->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)||
                       !object->m_bDirectControl||!object->used_ai_locations()||
                       !object->interactive()||!object->can_switch_online()||
                       !object->can_switch_offline()||bool(object->m_bOnline)!=bool(l->online)||
                       object->m_tGraphID!=l->graph)continue;
                    const float distance=actor_position.distance_to(object->o_Position);
                    // Never remove a nearby guest-visible creature to match
                    // the host's different streaming radius.
                    if(h->online&&!object->m_bOnline&&distance<=manager.online_distance()&&in_bucket(object))
                        manager.try_switch_online(object);
                    else if(!h->online&&object->m_bOnline&&distance>manager.offline_distance())
                        manager.try_switch_offline(object);
                    if(bool(object->m_bOnline)==bool(h->online))++report.switched;
                }else if(l->kind=="squad"&&here.exact_group(*l,host,*h)){
                    auto it=group_candidates.find(key);
                    if(it==group_candidates.end()||it->second.size()!=1)continue;
                    auto* group=it->second.front();
                    if(!group||group->m_story_id!=ALife::_STORY_ID(-1)||
                       group->ID_Parent!=ALife::_OBJECT_ID(-1)||
                       bool(group->m_bOnline)!=bool(l->online)||
                       group->m_tGraphID!=l->graph||!group->can_switch_online()||
                       !group->can_switch_offline()||group->squad_members().size()!=l->members)continue;
                    bool allowed=true,member_in_online_range=false;
                    for(const auto& member:group->squad_members()){
                        auto* npc=member.second;
                        if(!npc||!npc->g_Alive()||npc->m_story_id!=ALife::_STORY_ID(-1)||
                           npc->ID_Parent!=ALife::_OBJECT_ID(-1)||
                           bool(npc->m_bOnline)!=bool(group->m_bOnline)||
                           !npc->can_switch_online()||!npc->can_switch_offline()||
                           !graph.valid_vertex_id(npc->m_tGraphID)||
                           graph.vertex(npc->m_tGraphID)->level_id()!=graph.vertex(group->m_tGraphID)->level_id()){
                            allowed=false;break;
                        }
                        const float distance=actor_position.distance_to(npc->o_Position);
                        if(h->online&&distance<=manager.online_distance())member_in_online_range=true;
                        if(!h->online&&distance<=manager.offline_distance()){allowed=false;break;}
                    }
                    if(!allowed)continue;
                    if(h->online&&!group->m_bOnline&&member_in_online_range)manager.try_switch_online(group);
                    else if(!h->online&&group->m_bOnline)manager.try_switch_offline(group);
                    if(bool(group->m_bOnline)==bool(h->online))++report.switched;
                }
            }
        }
        if(observed){
            Msg("[CST ALife authority] %s | ambiguous=%u online_diff=%u life_diff=%u site_diff=%u new=%u removed=%u",
                report.text().c_str(),report.ambiguous,report.online_diff,report.life_diff,
                report.site_diff,report.registered,report.unregistered);
        }
        std::map<std::string,cst_zone::Row> locals;''')
# 0.16.13 - one safe native edge per update, routing to confirmed destination.
edit(zone,'if(corrected>=4||!cst_zone::mailbox.still_current(request))break;',
    'if(corrected>=8||!cst_zone::mailbox.still_current(request))break;')
edit(zone,'''            // Accept only an existing direct graph edge and canonical local
            // graph coordinates, never a remote raw position.
            CGameGraph::const_iterator begin,end;
            graph.begin(object->m_tGraphID,begin,end);
            bool adjacent=false;
            for(;begin!=end;++begin)if(graph.value(object->m_tGraphID,begin)==remote.graph){adjacent=true;break;}
            if(!adjacent)continue;
            const auto& buckets=graph_registry.objects();
            if(object->m_tGraphID>=buckets.size()||remote.graph>=buckets.size())continue;
            const auto& source=buckets[object->m_tGraphID].objects().objects();
            const auto& dest=buckets[remote.graph].objects().objects();
            auto member=source.find(object->ID);
            if(member==source.end()||member->second!=object||dest.count(object->ID))continue;
            manager.teleport_object(object->ID,(GameGraph::_GRAPH_ID)remote.graph,vertex->level_vertex_id(),vertex->level_point());''',
    '''            // Plan several native graph edges but execute only the first.
            // Never route through either player's loaded map.
            auto allowed=[&](unsigned v){
                if(!graph.valid_vertex_id(v)||!graph.accessible(v))return false;
                const auto map_name=graph.header().level(graph.vertex(v)->level_id()).name();
                return map_name.c_str()&&request.map!=map_name.c_str()&&request.remote.census.scope!=map_name.c_str();
            };
            auto neighbors=[&](unsigned v){
                std::vector<unsigned> out;
                CGameGraph::const_iterator begin,end;
                graph.begin((GameGraph::_GRAPH_ID)v,begin,end);
                for(;begin!=end;++begin)out.push_back(graph.value((GameGraph::_GRAPH_ID)v,begin));
                return out;
            };
            const auto hop=cst_authority::first_hop(object->m_tGraphID,remote.graph,neighbors,allowed);
            if(hop==cst_authority::no_hop)continue;
            const auto& buckets=graph_registry.objects();
            if(object->m_tGraphID>=buckets.size()||hop>=buckets.size())continue;
            const auto& source=buckets[object->m_tGraphID].objects().objects();
            const auto& dest=buckets[hop].objects().objects();
            auto member=source.find(object->ID);
            if(member==source.end()||member->second!=object||dest.count(object->ID))continue;
            const auto* next=graph.vertex((GameGraph::_GRAPH_ID)hop);
            manager.teleport_object(object->ID,(GameGraph::_GRAPH_ID)hop,next->level_vertex_id(),next->level_point());
            ++report.routed;''')
edit(zone,'''    }else tracker.clear();
    cst_zone::mailbox.publish(request,cst_zone::scan(census),corrected);''',
    '''    }else {tracker.clear();history.clear();}
    cst_zone::mailbox.publish(request,cst_zone::scan(census),corrected,report.text());''')
# Reset revision history on host/map changes, option changes, and rollback.
edit(mail,'std::string map,latest;','std::string map,latest,authority_report;')
edit(mail,'if(role!=r||map!=m){++generation;latest.clear();captured={};corrected=0;}',
    '''if(role!=r||map!=m||reconcile!=enabled||remote.owner!=snap.owner||
           (remote.owner&&snap.owner&&(remote.census.scope!=snap.census.scope||snap.revision<remote.revision))){
            ++generation;latest.clear();authority_report.clear();captured={};corrected=0;
        }''')
edit(mail,'role=0;map.clear();latest.clear();','role=0;map.clear();latest.clear();authority_report.clear();')
edit(mail,'void publish(const Request& r,std::string s,unsigned count){',
    'void publish(const Request& r,std::string s,unsigned count,std::string report={}){')
edit(mail,'latest=std::move(s);corrected=count;','latest=std::move(s);corrected=count;authority_report=std::move(report);')
edit(mail,'    std::pair<std::string,unsigned> get(){',
    '''    std::string report(){
        std::lock_guard<std::mutex> l(mutex);
        if(Clock::now()-captured>std::chrono::seconds(3))return {};
        return authority_report;
    }
    std::pair<std::string,unsigned> get(){''')
edit(hook,'if(zone_reconcile)zone_hud+=" corrected "+std::to_string(zone_corrected);',
    '''if(zone_reconcile){
            zone_hud+=" | corrected "+std::to_string(zone_corrected);
            const auto report=cst_zone::mailbox.report();
            if(!report.empty())zone_hud+=" | "+report;
        }''')

# 0.16.10/0.16.11 - actual native locomotion state from the host, optional
# backwards-compatible A extension; existing yaw/speed and X fields remain.
for folder in (Path("src"),Path("engine"),root):
    p=folder/"cst_npc_detail.hpp"
    edit(p,"float speed=0;","float speed=0;\n    bool locomotion=false;\n    unsigned stance=0,gait=0;")
    edit(p,"d.speed<=100)));",
        "d.speed<=100))&&(!d.locomotion||(d.extended&&d.stance<=2&&d.gait<=3)));")
    edit(p,'''        d.extended=true;
    }
    if(!valid(d)''',
        '''        d.extended=true;
        in>>std::ws;
        if(!in.eof()){
            std::string tag;
            if(!(in>>tag>>d.stance>>d.gait)||tag!="A")return false;
            d.locomotion=true;
        }
    }
    if(!valid(d)''')
    edit(p,'''<<d.flags<<' '<<d.speed;''',
        '''<<d.flags<<' '<<d.speed;
    if(d.present&&d.locomotion)out<<" A "<<d.stance<<' '<<d.gait;''')
    edit(p,"a.speed==b.speed;","a.speed==b.speed&&a.locomotion==b.locomotion&&a.stance==b.stance&&a.gait==b.gait;")
edit(hook,'#include "character_info.h"','#include "character_info.h"\n#include "ai/stalker/ai_stalker.h"\n#include "stalker_movement_manager_smart_cover.h"')
edit(hook,'if(e.g_Alive())d.speed=normalized(std::abs(monster->movement().speed()),100.f);',
    '''if(e.g_Alive()){
                d.speed=normalized(std::abs(monster->movement().speed()),100.f);
                if(auto* stalker=smart_cast<CAI_Stalker*>(monster)){
                    const auto& move=stalker->movement();
                    d.locomotion=true;
                    d.stance=move.body_state()==MonsterSpace::eBodyStateCrouch?2u:
                        move.body_state()==MonsterSpace::eBodyStateStand?1u:0u;
                    d.gait=move.movement_type()==MonsterSpace::eMovementTypeStand?1u:
                        move.movement_type()==MonsterSpace::eMovementTypeWalk?2u:
                        move.movement_type()==MonsterSpace::eMovementTypeRun?3u:0u;
                }
            }''')
edit(root/"movement_manager.h","    void cst_expire_follow();",
    "    void cst_expire_follow();\n    bool cst_follow_active() const;")
with (root/"movement_manager.cpp").open("a",encoding="utf-8") as f:
    f.write('''
bool CMovementManager::cst_follow_active() const{
    return m_cst_vertex!=u32(-1)&&s32(m_cst_until-Device.dwTimeGlobal)>0&&m_path_type==ePathTypeLevelPath;
}
''')
monster=root/"CustomMonster.cpp"
edit(monster,'#include "InventoryOwner.h"','#include "InventoryOwner.h"\n#include "ai/stalker/ai_stalker.h"\n#include "stalker_movement_manager_smart_cover.h"')
edit(root/"CustomMonster.h","    bool cst_can_follow();",'''    bool cst_can_follow();
    bool cst_apply_pose(float yaw,unsigned stance,unsigned gait,bool idle);
    void cst_expire_pose();
    void cst_release_idle(){cst_idle_until=0;}''')
edit(root/"CustomMonster.h","    u32 cst_idle_until=0,cst_busy_until=0;",
    '''    u32 cst_idle_until=0,cst_busy_until=0;
    u32 cst_pose_until=0;
    unsigned cst_old_stance=0,cst_old_gait=0,cst_last_stance=0,cst_last_gait=0;
    bool cst_stance_set=false,cst_gait_set=false;''')
edit(monster,'void CCustomMonster::cst_clear_leases(){cst_idle_until=0;cst_busy_until=0;}',
    '''void CCustomMonster::cst_clear_leases(){
    cst_idle_until=0;cst_busy_until=0;cst_pose_until=0;
    cst_stance_set=cst_gait_set=false;
}
void CCustomMonster::cst_expire_pose(){
    if(!cst_pose_until)return;
    const bool safe=cst_can_follow()&&!bfScriptAnimation();
    if(safe&&s32(cst_pose_until-Device.dwTimeGlobal)>0)return;
    if(safe){
        if(auto* stalker=smart_cast<CAI_Stalker*>(this)){
            auto& m=stalker->movement();
            if(cst_gait_set&&unsigned(m.target_movement_type())==cst_last_gait)
                m.set_movement_type(static_cast<MonsterSpace::EMovementType>(cst_old_gait));
            if(cst_stance_set&&unsigned(m.target_body_state())==cst_last_stance){
                const auto old=static_cast<MonsterSpace::EBodyState>(cst_old_stance);
                if(old!=MonsterSpace::eBodyStateCrouch||m.target_mental_state()!=MonsterSpace::eMentalStateFree)
                    m.set_body_state(old);
            }
        }
    }
    // Local script, dialog, or enemy state owns the controller again.
    cst_pose_until=0;cst_stance_set=cst_gait_set=false;
}
bool CCustomMonster::cst_apply_pose(float yaw,unsigned stance,unsigned gait,bool idle){
    cst_expire_pose();
    if(!cst_can_follow()||bfScriptAnimation()||!std::isfinite(yaw)||std::abs(yaw)>3.142f||
       stance>2||gait>3)return false;
    bool applied=false;
    // The engine stores body yaw with the inverse sign of the captured
    // forward vector. Update its TARGET; native animation blends the turn.
    if(idle&&std::abs(movement().speed())<.2f){
        movement().m_body.target.yaw=angle_normalize_signed(-yaw);
        applied=true;
    }
    auto* stalker=smart_cast<CAI_Stalker*>(this);
    if(!stalker||stalker->wounded())return applied;
    auto& m=stalker->movement();
    if(!idle&&!movement().cst_follow_active())return applied;
    if(stance){
        const auto desired=stance==2?MonsterSpace::eBodyStateCrouch:MonsterSpace::eBodyStateStand;
        if(desired!=MonsterSpace::eBodyStateCrouch||m.target_mental_state()!=MonsterSpace::eMentalStateFree){
            if(!cst_stance_set||unsigned(m.target_body_state())!=cst_last_stance)
                cst_old_stance=unsigned(m.target_body_state());
            cst_last_stance=unsigned(desired);cst_stance_set=true;m.set_body_state(desired);applied=true;
        }
    }
    if(gait&&((idle&&gait==1)||(!idle&&gait>=2))){
        const auto desired=gait==1?MonsterSpace::eMovementTypeStand:
            gait==2?MonsterSpace::eMovementTypeWalk:MonsterSpace::eMovementTypeRun;
        if(!cst_gait_set||unsigned(m.target_movement_type())!=cst_last_gait)
            cst_old_gait=unsigned(m.target_movement_type());
        cst_last_gait=unsigned(desired);cst_gait_set=true;m.set_movement_type(desired);applied=true;
    }
    if(cst_stance_set||cst_gait_set)cst_pose_until=Device.dwTimeGlobal+1250;
    return applied;
}''')
edit(monster,'''        !g_Alive() || GetScriptControl() || animation_movement_controlled()){''',
    '''        !cst_can_follow() || bfScriptAnimation()){''')
edit(monster,'''    if(!IsGameTypeSingle()||!g_Alive()||GetTmpPreDestroy()||H_Parent()||
        !m_movement_manager||GetScriptControl()||animation_movement_controlled()||
        std::abs(movement().speed())>.15f)return false;''',
    '''    if(!cst_can_follow()||bfScriptAnimation()||std::abs(movement().speed())>.15f)return false;''')
for path in (monster,root/"ai/stalker/ai_stalker.cpp"):
    edit(path,'    if(g_Alive()) movement().cst_expire_follow();',
        '    if(g_Alive()){movement().cst_expire_follow();cst_expire_pose();}')
edit(hook,'unsigned expanded_matched=0,idle_count=0,health_count=0,life_count=0,busy_count=0;',
    'unsigned expanded_matched=0,idle_count=0,health_count=0,life_count=0,busy_count=0,pose_count=0;')
edit(hook,'expanded_matched=(unsigned)matches.size();idle_count=health_count=life_count=busy_count=0;',
    'expanded_matched=(unsigned)matches.size();idle_count=health_count=life_count=busy_count=pose_count=0;')
edit(hook,'if(host_idle&&cst_exp::idle_lease(local,host)&&npc->cst_host_idle())++idle_count;',
    '''const bool idle=cst_exp::idle_lease(local,host);
            if(!idle)npc->cst_release_idle();
            if(host_idle&&idle&&npc->cst_host_idle())++idle_count;
            if(native_npc&&cst_exp::eligible(local,host)&&host.alive&&local.group==host.group&&
               (idle||host.detail.speed>.15f)&&
               npc->cst_apply_pose(host.detail.yaw,host.detail.locomotion?host.detail.stance:0,
                   host.detail.locomotion?host.detail.gait:0,idle))++pose_count;''')
edit(hook,'expanded_matched=idle_count=health_count=life_count=busy_count=0;',
    'expanded_matched=idle_count=health_count=life_count=busy_count=pose_count=0;')
edit(hook,'+" busy "+std::to_string(busy_count);','+" busy "+std::to_string(busy_count)+" pose "+std::to_string(pose_count);')
# Host migrations must discard the previous host's pending zone authority.
edit("src/bridge.cpp",'if(current_host!=host) { reset_party();checkpoint.reset();',
    'if(current_host!=host) { reset_zone();reset_party();checkpoint.reset();')

# 0.17.0 - integrate version and register regression tests. No build here.
edit(hook,"[CST 0.16.8] frame hook active:","[CST 0.17.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.8","0.17.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire"):
    edit(f"tests/{name}_test.py","0.16.8","0.17.0")
p=Path("ci/alife_scale_wire_test.py")
Path("tests/alife_scale_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.16.8","0.17.0"),encoding="utf-8")
copyfile("ci/alife_authority_test.cpp","tests/alife_authority_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_authority_test tests/alife_authority_test.cpp)\nadd_test(NAME alife_authority COMMAND cst_authority_test)\n")
old=Path("ci-runtime/CST_0.16.8_README.txt")
new=old.with_name("CST_0.17.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.16.8 - A-Life Coverage","0.17.0 - Unified A-Life foundation",1)+"""

0.17.0 combines development stages 0.16.9 through 0.16.13:
- complete contiguous host census history and registered/unregistered events;
- bounded native online/offline transitions for uniquely matched, existing
  standalone mutants and existing squads with exact member sets;
- NPC host locomotion metadata (stance/gait) and bounded native movement
  target leases, stationary facing, script/dialog/enemy safeguards;
- squad membership and smart terrain consistency diagnostics;
- multi-edge offline routing, one validated native edge per update;
- reset on host changes, map loads, incomplete or gapped registry data.
These are experimental mechanisms, not fully authoritative multiplayer
AI. Missing registry entries are reported, NOT automatically created or
deleted. Actual animation IDs/phases, scripted behaviors, all group
membership changes, and cross-map AI simulation remain local. Online/offline
switches respect native streaming distance on the guest. Source integration
and tests are pending Windows compilation and real two-PC testing.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.16.8","0.17.0")+
    "\n0.17.0: журнал реестра, штатные online/offline-переходы существующих объектов, "
    "сверка состава отрядов, стойка и тип движения NPC, расширенная маршрутизация Offline A-Life. "
    "Полная единая симуляция, создание/удаление новых NPC и сюжет пока не готовы. "
    "Новая версия экспериментальная; сборка выполняется вручную.\n",encoding="utf-8")
print("CST 0.17.0 unified A-Life foundation overlay applied")
