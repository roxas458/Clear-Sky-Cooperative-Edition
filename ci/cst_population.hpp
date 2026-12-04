#pragma once
#include "cst_zone_census.hpp"
#include <array>
#include <tuple>
namespace cst_population {
struct Counts {
    unsigned host=0,guest=0,matched=0,missing=0,extra=0,ambiguous=0;
};
struct AreaCounts {
    unsigned host_alive=0,guest_alive=0,host_dead=0,guest_dead=0;
};
struct Report {
    bool ready=false;
    std::array<Counts,3> kinds{};
    unsigned life_mismatch=0,location_mismatch=0,team_mismatch=0,
        squad_mismatch=0,site_mismatch=0,online_only=0;
    unsigned name_mismatch=0,model_mismatch=0,profile_mismatch=0,
        faction_mismatch=0,profile_unavailable=0,profile_compared=0,area_mismatch=0;
    // Alive/dead humans grouped by actual level and native team.
    std::map<std::pair<std::string,unsigned>,AreaCounts> areas;
    // Observed living NPC affiliation at a named smart terrain, not legal
    // ownership or control of a base. Identity sets catch equal-size swaps.
    using SiteKey=std::tuple<std::string,std::string,unsigned>;
    std::map<SiteKey,std::set<std::string>> host_sites,guest_sites;
    unsigned sites_mismatch=0,rosters_mismatch=0;
    unsigned native_faction_compared=0,native_faction_diff=0,native_faction_unknown=0,
        native_task_diff=0,native_task_compared=0;
};
inline unsigned kind(const cst_zone::Row& r){return r.kind=="npc"?0:r.kind=="mutant"?1:2;}
struct Index {
    std::map<std::string,std::vector<const cst_zone::Row*>> keys;
    std::map<std::string,unsigned> names;
    void add(const cst_zone::Row& r){keys[cst_zone::key(r)].push_back(&r);++names[r.name];}
    bool unique(const std::vector<const cst_zone::Row*>& rows)const{
        return rows.size()==1&&rows.front()->name!="unknown"&&names.at(rows.front()->name)==1;
    }
};
// Check membership against the actual census rows, not just squad counts.
// No inference from partial lists, dangling links or duplicate squad names.
inline bool coherent(const cst_zone::Census& c){
    std::map<std::string,const cst_zone::Row*> squads;
    std::map<std::string,unsigned> members,names;
    for(const auto& r:c.rows){
        if(r.name=="unknown"||r.squad=="unknown"||r.site=="unknown")return false;
        ++names[r.name];
        if(r.kind=="squad"&&!squads.emplace(r.name,&r).second)return false;
    }
    for(const auto& r:c.rows)if(r.kind!="squad"&&r.squad!="-"){
        if(!squads.count(r.squad)||names.at(r.squad)!=1)return false;
        ++members[r.squad];
    }
    for(const auto& s:squads)if(s.second->members!=members[s.first])return false;
    return true;
}
inline Report compare(const cst_zone::Census& guest,const cst_zone::Census& host){
    Report out;
    if(!guest.complete||!host.complete||guest.scope!=host.scope||
        !cst_zone::valid(guest)||!cst_zone::valid(host)||
        !cst_zone::compatible(guest,host)||!coherent(guest)||!coherent(host))return out;
    Index a,b;
    std::map<std::string,std::set<std::string>> host_rosters,guest_rosters;
    for(const auto& r:host.rows){
        if(r.kind!="squad"&&r.squad!="-")host_rosters[r.squad].insert(cst_zone::key(r));
        if(r.kind=="npc"&&r.alive&&r.site!="-")out.host_sites[{r.level,r.site,r.team}].insert(cst_zone::key(r));
        a.add(r);++out.kinds[kind(r)].host;
        if(r.kind=="npc"){
            auto& area=out.areas[{r.level,r.team}];
            if(r.alive)++area.host_alive;else ++area.host_dead;
        }
    }
    for(const auto& r:guest.rows){
        if(r.kind!="squad"&&r.squad!="-")guest_rosters[r.squad].insert(cst_zone::key(r));
        if(r.kind=="npc"&&r.alive&&r.site!="-")out.guest_sites[{r.level,r.site,r.team}].insert(cst_zone::key(r));
        b.add(r);++out.kinds[kind(r)].guest;
        if(r.kind=="npc"){
            auto& area=out.areas[{r.level,r.team}];
            if(r.alive)++area.guest_alive;else ++area.guest_dead;
        }
    }
    for(const auto& item:host_rosters)if(guest_rosters[item.first]!=item.second)++out.rosters_mismatch;
    for(const auto& item:guest_rosters)if(!host_rosters.count(item.first))++out.rosters_mismatch;
    for(const auto& item:out.host_sites)if(out.guest_sites[item.first]!=item.second)++out.sites_mismatch;
    for(const auto& item:out.guest_sites)if(!out.host_sites.count(item.first))++out.sites_mismatch;
    for(const auto& item:out.areas){
        const auto& area=item.second;
        if(area.host_alive!=area.guest_alive||area.host_dead!=area.guest_dead)++out.area_mismatch;
    }
    for(const auto& item:a.keys){
        const auto& rows=item.second;const auto& h=*rows.front();auto& c=out.kinds[kind(h)];
        auto it=b.keys.find(item.first);
        if(!a.unique(rows)||(it!=b.keys.end()&&!b.unique(it->second))){
            ++c.ambiguous;continue;
        }
        if(it==b.keys.end()){
            if(b.names.count(h.name))++c.ambiguous;
            else ++c.missing;
            continue;
        }
        const auto& g=*it->second.front();++c.matched;
        if(h.alive!=g.alive)++out.life_mismatch;
        if(h.level!=g.level)++out.location_mismatch;
        if(h.team!=g.team)++out.team_mismatch;
        if(h.squad!=g.squad||(h.kind=="squad"&&h.members!=g.members))++out.squad_mismatch;
        if(h.site!=g.site)++out.site_mismatch;
        if(h.online!=g.online)++out.online_only;
        if(h.kind=="npc"){
            if(h.native_community>=0&&g.native_community>=0){
                ++out.native_faction_compared;
                if(h.native_community!=g.native_community)++out.native_faction_diff;
            }else ++out.native_faction_unknown;
            if(h.native_task&&g.native_task&&h.site==g.site&&h.level==g.level){
                ++out.native_task_compared;
                if(h.native_task!=g.native_task)++out.native_task_diff;
            }
            const auto& hd=h.appearance;const auto& gd=g.appearance;
            // R rows have no appearance data. Missing metadata is unknown,
            // never evidence of a match or a different model.
            if(cst_zone::human_appearance(h)&&cst_zone::human_appearance(g)){
                ++out.profile_compared;
                if(hd.display_name!=gd.display_name)++out.name_mismatch;
                if(hd.model!=gd.model)++out.model_mismatch;
                if(!cst_detail::same_profile(hd.profile,gd.profile))++out.profile_mismatch;
                if(hd.profile.community!=gd.profile.community)++out.faction_mismatch;
            }else ++out.profile_unavailable;
        }
    }
    for(const auto& item:b.keys)if(!a.keys.count(item.first)){
        const auto& rows=item.second;auto& c=out.kinds[kind(*rows.front())];
        if(!b.unique(rows)||a.names.count(rows.front()->name))++c.ambiguous;
        else ++c.extra;
    }
    out.ready=true;return out;
}
inline std::string hud(const Report& r){
    if(!r.ready)return " | Population: waiting for complete compatible rosters";
    const auto& n=r.kinds[0];const auto& m=r.kinds[1];const auto& s=r.kinds[2];
    return " | NPC H/G "+std::to_string(n.host)+"/"+std::to_string(n.guest)+
        " missing "+std::to_string(n.missing)+" extra "+std::to_string(n.extra)+
        " ambiguous "+std::to_string(n.ambiguous)+
        " | Mutants missing/extra "+std::to_string(m.missing)+"/"+std::to_string(m.extra)+
        " | Squads missing/extra "+std::to_string(s.missing)+"/"+std::to_string(s.extra)+
        " links "+std::to_string(r.squad_mismatch)+
        " rosters diff "+std::to_string(r.rosters_mismatch)+
        " | Site affiliation diff "+std::to_string(r.sites_mismatch)+
        " | NPC areas diff "+std::to_string(r.area_mismatch)+
        " teams diff "+std::to_string(r.team_mismatch)+
        " | NPC profiles "+std::to_string(r.profile_compared)+
        " unknown "+std::to_string(r.profile_unavailable)+
        " names/models/factions "+std::to_string(r.name_mismatch)+"/"+
        std::to_string(r.model_mismatch)+"/"+std::to_string(r.faction_mismatch)+
        " profile diff "+std::to_string(r.profile_mismatch)+
        " | native factions diff/checked/unknown "+std::to_string(r.native_faction_diff)+"/"+
        std::to_string(r.native_faction_compared)+"/"+std::to_string(r.native_faction_unknown)+
        " tasks diff/checked "+std::to_string(r.native_task_diff)+"/"+std::to_string(r.native_task_compared);
}
}
