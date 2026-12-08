// Included from alife_update_manager.cpp only, after the engine headers.
#include "csce_zone_mailbox.hpp"
#include "csce_census_order.hpp"
#include "csce_entity_replication.hpp"
#include "csce_alife_authority.hpp"
#include "xrServer_Objects_ALife_Monsters.h"
#include "xrAICore/Navigation/game_graph.h"
#include "ai_space.h"
#include "specific_character.h"
#include "csce_human_capture.inc"

namespace {
std::string cst_zone_name(const CSE_ALifeDynamicObject* object) {
    if(!object)return "unknown";
    const auto* name=object->name_replace();
    return name&&csce_zone::token(name)&&std::string(name)!="-"?name:"unknown";
}
bool cst_zone_free(CSE_ALifeMonsterAbstract* creature) {
    return creature && smart_cast<CSE_ALifeMonsterBase*>(creature) &&
        !creature->m_bOnline && creature->g_Alive() &&
        creature->m_story_id==ALife::_STORY_ID(-1) &&
        creature->m_group_id==ALife::_OBJECT_ID(-1) &&
        creature->m_smart_terrain_id==ALife::_OBJECT_ID(-1) &&
        creature->ID_Parent==ALife::_OBJECT_ID(-1) && creature->children.empty() &&
        creature->m_bDirectControl && creature->used_ai_locations() &&
        creature->interactive() && creature->move_offline();
}
#include "csce_entity_engine.inc"
void cst_zone_update(CALifeUpdateManager& manager, const CALifeObjectRegistry& registry,const CALifeGraphRegistry& graph_registry) {
    const auto request=csce_zone::mailbox.request();
    if(!request.role||!ai().get_game_graph())return;
    const auto& graph=ai().game_graph();
    auto level=manager.level_name();
    if(!level.c_str()||request.map!=level.c_str())return;
    csce_zone::Census census;
    census.scope=request.map;
    census.guid0=graph.header().guid().g[0];census.guid1=graph.header().guid().g[1];
    census.vertices=graph.header().vertex_count();
    std::map<std::pair<std::string,unsigned>,csce_zone::Area> areas;
    std::vector<csce_zone::Row> rows;
    std::map<std::string,std::vector<CSE_ALifeMonsterAbstract*>> candidates;
    std::map<std::string,std::vector<CSE_ALifeOnlineOfflineGroup*>> group_candidates;
    std::map<std::string,unsigned> identities;
    bool complete=true,areas_complete=true;
    for(const auto& item:registry.objects()) {
        auto* object=item.second;
        if(!object)continue;
        auto* creature=smart_cast<CSE_ALifeMonsterAbstract*>(object);
        auto* group=smart_cast<CSE_ALifeOnlineOfflineGroup*>(object);
        if(!creature&&!group)continue;
        ++census.total;
        if(!graph.valid_vertex_id(object->m_tGraphID)){complete=areas_complete=false;continue;}
        const auto level_id=graph.vertex(object->m_tGraphID)->level_id();
        auto level_name=graph.header().level(level_id).name();
        if(!level_name.c_str()||!csce_zone::token(level_name.c_str())){complete=areas_complete=false;continue;}
        csce_zone::Row r;
        r.kind=group?"squad":smart_cast<CSE_ALifeHumanAbstract*>(creature)?"npc":"mutant";
        r.section=object->s_name.c_str()?object->s_name.c_str():"-";
        r.name=cst_zone_name(object);
        r.level=level_name.c_str();r.graph=object->m_tGraphID;r.online=object->m_bOnline?1:0;
        if(object->m_story_id!=ALife::_STORY_ID(-1))r.story=uint64_t(object->m_story_id)+1;
        if(group){
            r.members=(unsigned)group->squad_members().size();r.alive=r.members?1:0;
            for(const auto& member:group->squad_members()){
                auto* m=member.second;
                if(member.first==ALife::_OBJECT_ID(-1)||!m||
                   registry.object(member.first,true)!=m||m->ID!=member.first||m->m_group_id!=group->ID)
                    complete=areas_complete=false;
            }
            r.team=255;
            if(!group->squad_members().empty()){
                const auto& entry=*group->squad_members().begin();
                auto* first=entry.second;
                if(entry.first!=ALife::_OBJECT_ID(-1)&&first&&
                   registry.object(entry.first,true)==first&&first->ID==entry.first&&first->m_group_id==group->ID)
                    r.team=first->s_team;
                else complete=areas_complete=false;
            }
        }else{
            r.team=creature->s_team;r.alive=creature->g_Alive()?1:0;
            if(creature->m_group_id!=ALife::_OBJECT_ID(-1)){
                auto* group_object=registry.object(creature->m_group_id,true);
                auto* parent_group=smart_cast<CSE_ALifeOnlineOfflineGroup*>(group_object);
                r.squad=cst_zone_name(group_object);
                if(!parent_group)complete=false;
                else{
                    const auto member=parent_group->squad_members().find(creature->ID);
                    if(member==parent_group->squad_members().end()||member->second!=creature)complete=false;
                }
            }
            if(creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)){
                auto* site=registry.object(creature->m_smart_terrain_id,true);
                r.site=cst_zone_name(site);
                if(!site||!smart_cast<CSE_ALifeSmartZone*>(site))
                    complete=false;
            }
            r.free_movement=cst_zone_free(creature)?1:0;
            if(r.kind=="npc"){
                if(auto* human=smart_cast<CSE_ALifeHumanAbstract*>(creature)){
                    const int community=static_cast<int>(human->Community());
                    if(human->Community()!=NO_COMMUNITY_INDEX&&community>=0&&community<=65535)r.native_community=community;
                    if(r.alive&&r.site!="-"&&r.site!="unknown"&&
                       creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)){
                        auto* site=registry.object(creature->m_smart_terrain_id,true);
                        if(site&&smart_cast<CSE_ALifeSmartZone*>(site))
                            r.native_task=creature->m_task_reached?2u:1u;
                    }
                }
                if(r.level!=census.scope)cst_capture_human(creature,r);
            }
        }
        auto& area=areas[{r.level,r.team}];area.level=r.level;area.team=r.team;
        if(group)++area.groups;else if(r.alive){++area.live;if(r.online)++area.online;}else ++area.dead;
        if(r.name=="unknown"||!csce_zone::valid(r)){complete=false;continue;}
        auto key=csce_zone::key(r);
        ++identities[key];if(creature)candidates[key].push_back(creature);
        if(group)group_candidates[key].push_back(group);
        rows.push_back(std::move(r));
    }
    for(auto& row:rows)if(identities[csce_zone::key(row)]!=1)row.free_movement=0;
    for(const auto& pair:areas){
        if(census.areas.size()>=csce_zone::area_limit){areas_complete=false;break;}
        census.areas.push_back(pair.second);
    }
    // Prioritize squad rows, then standalone offline candidates, then other
    // entities. Aggregate population includes all valid registry entries.
    csce_census_order::sort(rows,[](const auto& row){return csce_zone::key(row);});
    census.complete=complete&&rows.size()<=csce_zone::row_limit;
    census.areas_complete=areas_complete;
    census.rows.assign(rows.begin(),rows.begin()+std::min(rows.size(),size_t(csce_zone::row_limit)));
    if(request.role==2){
        csce_zone::mailbox.publish(request,csce_zone::scan(census),0);
        return;
    }
    // A guest may opt into bounded, adjacent graph movement of already
    // registered, standalone offline mutants. No arbitrary spawn/delete.
    static csce_zone::Tracker tracker;
    static csce_authority::History history;
    csce_authority::Report report;
    static uint64_t generation=0;
    if(generation!=request.gen){tracker.clear();history.clear();generation=request.gen;}
    const unsigned entity_changes=cst_entity_update(manager,registry,request,census,rows);
    if(entity_changes){
        tracker.clear();history.clear();
        csce_zone::mailbox.publish(request,{},entity_changes);
        return;
    }
    unsigned corrected=0;
    if(request.reconcile&&request.remote.owner&&csce_zone::compatible(census,request.remote.census)){
        auto confirmed=tracker.confirmed(request.remote);
        // Only a contiguous pair of COMPLETE host snapshots may authorize a
        // lifecycle change. Partial/gapped snapshots establish a new baseline.
        const bool observed=history.observe(request.remote);
        report=csce_authority::compare(census,request.remote.census,history);
        if(observed&&report.complete&&request.remote.census.scope==request.map&&graph_registry.actor()){
            csce_authority::Index here(census.rows),host(request.remote.census.rows);
            const auto& buckets=graph_registry.objects();
            const auto& actor_position=graph_registry.actor()->o_Position;
            auto in_bucket=[&](CSE_ALifeDynamicObject* object){
                if(object->m_tGraphID>=buckets.size())return false;
                const auto& objects=buckets[object->m_tGraphID].objects().objects();
                auto i=objects.find(object->ID);
                return i!=objects.end()&&i->second==object;
            };
            for(const auto& key:history.confirmed){
                if(report.switched>=4||!csce_zone::mailbox.still_current(request))break;
                const auto* l=here.find(key);const auto* h=host.find(key);
                if(!l||!h||!csce_authority::switch_candidate(*l,*h,request.map))continue;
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
            Msg("[CSCE ALife authority] %s | ambiguous=%u online_diff=%u life_diff=%u site_diff=%u new=%u removed=%u",
                report.text().c_str(),report.ambiguous,report.online_diff,report.life_diff,
                report.site_diff,report.registered,report.unregistered);
        }
        csce_authority::Index route_local(census.rows),route_host(request.remote.census.rows);
        std::map<std::string,csce_zone::Row> locals;
        for(const auto& row:rows)if(row.free_movement||csce_zone::human_appearance(row))
            locals.emplace(csce_zone::key(row),row);
        for(const auto& remote:request.remote.census.rows){
            if(corrected>=8||!csce_zone::mailbox.still_current(request))break;
            auto key=csce_zone::key(remote);
            const bool human=remote.kind=="npc";
            if(!observed||!report.complete||!history.confirmed.count(key)||
               (!human&&!confirmed.count(key))||!route_local.find(key)||!route_host.find(key))continue;
            auto local=locals.find(key);auto candidate=candidates.find(key);
            if(local==locals.end()||candidate==candidates.end()||candidate->second.size()!=1)continue;
            const auto& l=local->second;
            if(human?!csce_zone::human_movable(l,remote,census,request.remote.census):
                !csce_zone::movable(l,remote,census,request.remote.census))continue;
            auto* object=candidate->second.front();
            if(!object||!graph.valid_vertex_id(remote.graph)||!graph.valid_vertex_id(object->m_tGraphID)||
                object->m_tGraphID!=l.graph||!graph.accessible(remote.graph)||
                cst_zone_name(object)!=l.name||l.section!=object->s_name.c_str()||object->s_team!=l.team)continue;
            if(human){
                auto live=l;live.appearance={};
                cst_capture_human(object,live);
                if(!csce_zone::human_movable(live,remote,census,request.remote.census))continue;
            }else if(!cst_zone_free(object))continue;
            auto* vertex=graph.vertex(remote.graph);
            if(graph.header().level(vertex->level_id()).name().c_str()!=remote.level)continue;
            // Plan several native graph edges but execute only the first.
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
            const auto hop=csce_authority::first_hop(object->m_tGraphID,remote.graph,neighbors,allowed);
            if(hop==csce_authority::no_hop)continue;
            const auto& buckets=graph_registry.objects();
            if(object->m_tGraphID>=buckets.size()||hop>=buckets.size())continue;
            const auto& source=buckets[object->m_tGraphID].objects().objects();
            const auto& dest=buckets[hop].objects().objects();
            auto member=source.find(object->ID);
            if(member==source.end()||member->second!=object||dest.count(object->ID))continue;
            const auto* next=graph.vertex((GameGraph::_GRAPH_ID)hop);
            manager.teleport_object(object->ID,(GameGraph::_GRAPH_ID)hop,next->level_vertex_id(),next->level_point());
            ++report.routed;
            ++corrected;
        }
    }else {tracker.clear();history.clear();}
    csce_zone::mailbox.publish(request,csce_zone::scan(census),corrected,report.text());
}
}
