// Included from alife_update_manager.cpp only, after the engine headers.
#include "cst_zone_mailbox.hpp"
#include "xrServer_Objects_ALife_Monsters.h"
#include "xrAICore/Navigation/game_graph.h"
#include "ai_space.h"

namespace {
std::string cst_zone_name(const CSE_ALifeDynamicObject* object) {
    if(!object)return "unknown";
    const auto* name=object->name_replace();
    return name&&cst_zone::token(name)&&std::string(name)!="-"?name:"unknown";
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
void cst_zone_update(CALifeUpdateManager& manager) {
    const auto request=cst_zone::mailbox.request();
    if(!request.role||!ai().get_game_graph())return;
    const auto& graph=ai().game_graph();
    auto level=manager.level_name();
    if(!level.c_str()||request.map!=level.c_str())return;
    cst_zone::Census census;
    census.scope=request.map;
    census.guid0=graph.header().guid().g[0];census.guid1=graph.header().guid().g[1];
    census.vertices=graph.header().vertex_count();
    std::map<std::pair<std::string,unsigned>,cst_zone::Area> areas;
    std::vector<cst_zone::Row> rows;
    std::map<std::string,std::vector<CSE_ALifeMonsterAbstract*>> candidates;
    std::map<std::string,unsigned> identities;
    bool complete=true,areas_complete=true;
    for(const auto& item:manager.objects().objects()) {
        auto* object=item.second;
        if(!object)continue;
        auto* creature=smart_cast<CSE_ALifeMonsterAbstract*>(object);
        auto* group=smart_cast<CSE_ALifeOnlineOfflineGroup*>(object);
        if(!creature&&!group)continue;
        ++census.total;
        if(!graph.valid_vertex_id(object->m_tGraphID)){complete=areas_complete=false;continue;}
        const auto level_id=graph.vertex(object->m_tGraphID)->level_id();
        auto level_name=graph.header().level(level_id).name();
        if(!level_name.c_str()||!cst_zone::token(level_name.c_str())){complete=areas_complete=false;continue;}
        cst_zone::Row r;
        r.kind=group?"squad":smart_cast<CSE_ALifeHumanAbstract*>(creature)?"npc":"mutant";
        r.section=object->s_name.c_str()?object->s_name.c_str():"-";
        r.name=cst_zone_name(object);
        r.level=level_name.c_str();r.graph=object->m_tGraphID;r.online=object->m_bOnline?1:0;
        if(object->m_story_id!=ALife::_STORY_ID(-1))r.story=uint64_t(object->m_story_id)+1;
        if(group){
            r.members=(unsigned)group->squad_members().size();r.alive=r.members?1:0;
            r.team=255;
            if(!group->squad_members().empty()){
                auto* first=group->squad_members().begin()->second;
                if(first)r.team=first->s_team;
            }
        }else{
            r.team=creature->s_team;r.alive=creature->g_Alive()?1:0;
            if(creature->m_group_id!=ALife::_OBJECT_ID(-1))
                r.squad=cst_zone_name(manager.objects().object(creature->m_group_id,true));
            if(creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1))
                r.site=cst_zone_name(manager.objects().object(creature->m_smart_terrain_id,true));
            r.free_movement=cst_zone_free(creature)?1:0;
        }
        auto& area=areas[{r.level,r.team}];area.level=r.level;area.team=r.team;
        if(group)++area.groups;else if(r.alive){++area.live;if(r.online)++area.online;}else ++area.dead;
        if(r.name=="unknown"||!cst_zone::valid(r)){complete=false;continue;}
        auto key=cst_zone::key(r);
        ++identities[key];if(creature)candidates[key].push_back(creature);
        rows.push_back(std::move(r));
    }
    for(auto& row:rows)if(identities[cst_zone::key(row)]!=1)row.free_movement=0;
    for(const auto& pair:areas){
        if(census.areas.size()>=cst_zone::area_limit){areas_complete=false;break;}
        census.areas.push_back(pair.second);
    }
    // Prioritize squad rows, then standalone offline candidates, then other
    // entities. Aggregate population includes all valid registry entries.
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){
        auto rank=[](const auto& r){return r.kind=="squad"?0:r.free_movement?1:2;};
        if(rank(a)!=rank(b))return rank(a)<rank(b);
        return cst_zone::key(a)<cst_zone::key(b);
    });
    census.complete=complete&&rows.size()<=cst_zone::row_limit;
    census.areas_complete=areas_complete;
    census.rows.assign(rows.begin(),rows.begin()+std::min(rows.size(),size_t(cst_zone::row_limit)));
    if(request.role==2){
        cst_zone::mailbox.publish(request,cst_zone::scan(census),0);
        return;
    }
    // A guest may opt into bounded, adjacent graph movement of already
    // registered, standalone offline mutants. No arbitrary spawn/delete.
    static cst_zone::Tracker tracker;
    static uint64_t generation=0;
    if(generation!=request.gen){tracker.clear();generation=request.gen;}
    unsigned corrected=0;
    if(request.reconcile&&request.remote.owner&&cst_zone::compatible(census,request.remote.census)){
        auto confirmed=tracker.confirmed(request.remote);
        std::map<std::string,cst_zone::Row> locals;
        for(const auto& row:rows)if(row.free_movement)locals.emplace(cst_zone::key(row),row);
        for(const auto& remote:request.remote.census.rows){
            if(corrected>=4||!cst_zone::mailbox.still_current(request))break;
            auto key=cst_zone::key(remote);
            if(!confirmed.count(key))continue;
            auto local=locals.find(key);auto candidate=candidates.find(key);
            if(local==locals.end()||candidate==candidates.end()||candidate->second.size()!=1||
                !cst_zone::movable(local->second,remote,census,request.remote.census))continue;
            auto* object=candidate->second.front();
            if(!cst_zone_free(object)||!graph.valid_vertex_id(remote.graph)||
                object->m_tGraphID!=local->second.graph||!graph.accessible(remote.graph))continue;
            auto* vertex=graph.vertex(remote.graph);
            if(graph.header().level(vertex->level_id()).name().c_str()!=remote.level)continue;
            // Accept only an existing direct graph edge and canonical local
            // graph coordinates, never a remote raw position.
            CGameGraph::const_iterator begin,end;
            graph.begin(object->m_tGraphID,begin,end);
            bool adjacent=false;
            for(;begin!=end;++begin)if(graph.value(object->m_tGraphID,begin)==remote.graph){adjacent=true;break;}
            if(!adjacent)continue;
            manager.teleport_object(object->ID,(GameGraph::_GRAPH_ID)remote.graph,vertex->level_vertex_id(),vertex->level_point());
            ++corrected;
        }
    }else tracker.clear();
    cst_zone::mailbox.publish(request,cst_zone::scan(census),corrected);
}
}
