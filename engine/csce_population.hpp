#pragma once
#include "csce_zone_census.hpp"
#include <array>
#include <tuple>
#include <map>
#include <set>
#include <algorithm>
#include <utility>
namespace csce_population {
struct Counts {
    unsigned host=0,guest=0,matched=0,missing=0,extra=0,ambiguous=0;
};
struct AreaCounts {
    unsigned host_alive=0,guest_alive=0,host_dead=0,guest_dead=0;
};
struct Report {
    bool ready=false,sample_ready=false,area_ready=false;
    unsigned sample_matched=0,sample_conflicts=0,sample_host_only=0,sample_guest_only=0;
    unsigned sample_ambiguous=0,summary_mismatch=0,graph_mismatch=0;
    unsigned sample_faction_checked=0,sample_faction_diff=0,sample_faction_unknown=0,
        sample_task_checked=0,sample_task_diff=0;
    std::array<Counts,3> kinds{};
    // Exact human identities from complete compatible registries only.
    // These sets are evidence of divergence, never creation/deletion orders.
    std::set<std::string> missing_humans,extra_humans,displaced_humans;
    unsigned stable_missing=0,stable_extra=0,stable_displaced=0;
    unsigned host_here_guest_elsewhere=0,guest_here_host_elsewhere=0;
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
inline unsigned kind(const csce_zone::Row& r){return r.kind=="npc"?0:r.kind=="mutant"?1:2;}
struct Index {
    std::map<std::string,std::vector<const csce_zone::Row*>> keys;
    std::map<std::string,unsigned> names;
    void add(const csce_zone::Row& r){keys[csce_zone::key(r)].push_back(&r);++names[r.name];}
    bool unique(const std::vector<const csce_zone::Row*>& rows)const{
        return rows.size()==1&&rows.front()->name!="unknown"&&names.at(rows.front()->name)==1;
    }
};
// Check membership against the actual census rows, not just squad counts.
// No inference from partial lists, dangling links or duplicate squad names.
inline bool coherent(const csce_zone::Census& c){
    std::map<std::string,const csce_zone::Row*> squads;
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
inline Report compare(const csce_zone::Census& guest,const csce_zone::Census& host){
    Report out;
    if(guest.scope!=host.scope||!csce_zone::valid(guest)||!csce_zone::valid(host)||
        !csce_zone::compatible(guest,host))return out;
    // The global area summaries are bounded independently of detailed rows.
    // They describe aggregate population, not exact identity or ownership.
    if(guest.areas_complete&&host.areas_complete){
        using Key=std::pair<std::string,unsigned>;
        using Value=std::tuple<unsigned,unsigned,unsigned,unsigned>;
        std::map<Key,Value> h,g;
        for(const auto& a:host.areas)h.emplace(Key{a.level,a.team},Value{a.live,a.online,a.dead,a.groups});
        for(const auto& a:guest.areas)g.emplace(Key{a.level,a.team},Value{a.live,a.online,a.dead,a.groups});
        for(const auto& row:h){
            const auto it=g.find(row.first);
            if(it==g.end()||it->second!=row.second)++out.summary_mismatch;
        }
        for(const auto& row:g)if(!h.count(row.first))++out.summary_mismatch;
        out.area_ready=true;
    }
    Index hs,gs;
    for(const auto& row:host.rows)hs.add(row);
    for(const auto& row:guest.rows)gs.add(row);
    for(const auto& row:hs.keys){
        const auto it=gs.keys.find(row.first);
        const auto& h=*row.second.front();
        if(!hs.unique(row.second)||(it!=gs.keys.end()&&!gs.unique(it->second))){
            ++out.sample_ambiguous;continue;
        }
        if(it==gs.keys.end()){
            if(gs.names.count(h.name))++out.sample_ambiguous;
            else ++out.sample_host_only;
            continue;
        }
        const auto& g=*it->second.front();
        ++out.sample_matched;
        if(h.kind=="npc"&&h.name==g.name){
            if(h.native_community>=0&&g.native_community>=0){
                ++out.sample_faction_checked;
                if(h.native_community!=g.native_community)++out.sample_faction_diff;
            }else ++out.sample_faction_unknown;
            if(h.alive&&g.alive&&h.level==g.level&&h.site==g.site&&
                h.site!="-"&&h.site!="unknown"&&h.native_task&&g.native_task){
                ++out.sample_task_checked;
                if(h.native_task!=g.native_task)++out.sample_task_diff;
            }
        }
        if(h.name!=g.name||h.level!=g.level||h.graph!=g.graph||h.alive!=g.alive||
           h.team!=g.team||h.online!=g.online||h.site!=g.site||h.squad!=g.squad||
           h.members!=g.members||
           (h.native_community>=0&&g.native_community>=0&&h.native_community!=g.native_community)||
           (h.native_task&&g.native_task&&h.native_task!=g.native_task))
            ++out.sample_conflicts;
    }
    for(const auto& row:gs.keys)if(!hs.keys.count(row.first)){
        if(!gs.unique(row.second)||hs.names.count(row.second.front()->name))++out.sample_ambiguous;
        else ++out.sample_guest_only;
    }
    out.sample_ready=true;
    // Sample-only observations never authorize reconciliation.
    if(!guest.complete||!host.complete||!coherent(guest)||!coherent(host))return out;
    // Sample and complete comparisons use the same validated row storage.
    // Reuse both identity indices instead of rebuilding them for full coverage.
    const Index& a=hs;const Index& b=gs;
    std::map<std::string,std::set<std::string>> host_rosters,guest_rosters;
    for(const auto& r:host.rows){
        const bool roster=r.kind!="squad"&&r.squad!="-";
        const bool site=r.kind=="npc"&&r.alive&&r.site!="-";
        if(roster||site){
            const auto key=csce_zone::key(r);
            if(roster)host_rosters[r.squad].insert(key);
            if(site)out.host_sites[{r.level,r.site,r.team}].insert(key);
        }
        ++out.kinds[kind(r)].host;
        if(r.kind=="npc"){
            auto& area=out.areas[{r.level,r.team}];
            if(r.alive)++area.host_alive;else ++area.host_dead;
        }
    }
    for(const auto& r:guest.rows){
        const bool roster=r.kind!="squad"&&r.squad!="-";
        const bool site=r.kind=="npc"&&r.alive&&r.site!="-";
        if(roster||site){
            const auto key=csce_zone::key(r);
            if(roster)guest_rosters[r.squad].insert(key);
            if(site)out.guest_sites[{r.level,r.site,r.team}].insert(key);
        }
        ++out.kinds[kind(r)].guest;
        if(r.kind=="npc"){
            auto& area=out.areas[{r.level,r.team}];
            if(r.alive)++area.guest_alive;else ++area.guest_dead;
        }
    }
    for(const auto& item:host_rosters){
        const auto it=guest_rosters.find(item.first);
        if(it==guest_rosters.end()||it->second!=item.second)++out.rosters_mismatch;
    }
    for(const auto& item:guest_rosters)if(!host_rosters.count(item.first))++out.rosters_mismatch;
    for(const auto& item:out.host_sites){
        const auto it=out.guest_sites.find(item.first);
        if(it==out.guest_sites.end()||it->second!=item.second)++out.sites_mismatch;
    }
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
            else{
                ++c.missing;
                if(h.kind=="npc"&&h.alive&&!h.story)out.missing_humans.insert(item.first);
            }
            continue;
        }
        const auto& g=*it->second.front();++c.matched;
        if(h.alive!=g.alive)++out.life_mismatch;
        if(h.level!=g.level){
            ++out.location_mismatch;
            if(h.kind=="npc"&&h.alive&&g.alive&&!h.story&&!g.story){
                if(h.level==host.scope)++out.host_here_guest_elsewhere;
                if(g.level==guest.scope)++out.guest_here_host_elsewhere;
                out.displaced_humans.insert(item.first);
            }
        }
        if(h.graph!=g.graph)++out.graph_mismatch;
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
            if(csce_zone::human_appearance(h)&&csce_zone::human_appearance(g)){
                ++out.profile_compared;
                if(hd.display_name!=gd.display_name)++out.name_mismatch;
                if(hd.model!=gd.model)++out.model_mismatch;
                if(!csce_detail::same_profile(hd.profile,gd.profile))++out.profile_mismatch;
                if(hd.profile.community!=gd.profile.community)++out.faction_mismatch;
            }else ++out.profile_unavailable;
        }
    }
    for(const auto& item:b.keys)if(!a.keys.count(item.first)){
        const auto& rows=item.second;auto& c=out.kinds[kind(*rows.front())];
        if(!b.unique(rows)||a.names.count(rows.front()->name))++c.ambiguous;
        else{
            ++c.extra;
            const auto& g=*rows.front();
            if(g.kind=="npc"&&g.alive&&!g.story)out.extra_humans.insert(item.first);
        }
    }
    out.ready=true;return out;
}
// Observe three distinct complete census revisions. Do not infer absence
// from sampled/partial coverage or carry evidence across maps or authorities.
class History {
    unsigned owner_=0,vertices_=0;
    uint64_t revision_=0,g0_=0,g1_=0;
    std::string scope_;
    csce_zone::Clock::time_point at_{};
    using Evidence=std::map<std::string,unsigned>;
    Evidence missing_,extra_,displaced_;
    static unsigned advance(Evidence& history,const std::set<std::string>& keys){
        Evidence next;unsigned stable=0;
        for(const auto& key:keys){
            const auto old=history.find(key);
            const unsigned count=old==history.end()?1u:(std::min)(3u,old->second+1u);
            next.emplace(key,count);if(count==3)++stable;
        }
        history=std::move(next);return stable;
    }
    static unsigned retain(Evidence& history,const std::set<std::string>& keys){
        unsigned n=0;
        for(auto it=history.begin();it!=history.end();){
            if(!keys.count(it->first))it=history.erase(it);
            else{if(it->second==3)++n;++it;}
        }
        return n;
    }
public:
    void clear(){owner_=vertices_=0;revision_=g0_=g1_=0;scope_.clear();at_={};missing_.clear();extra_.clear();displaced_.clear();}
    Report update(const csce_zone::Census& guest,const csce_zone::Snapshot& host,
                  csce_zone::Clock::time_point now=csce_zone::Clock::now()){
        auto out=compare(guest,host.census);
        const auto& c=host.census;
        if(!host.owner||!host.revision||!out.ready){clear();return out;}
        if(owner_!=host.owner||scope_!=c.scope||g0_!=c.guid0||g1_!=c.guid1||vertices_!=c.vertices||
           now<at_)clear();
        if(owner_&&host.revision<revision_)return out;
        if(owner_&&now-at_>std::chrono::seconds(3)){
            missing_.clear();extra_.clear();displaced_.clear();
            if(host.revision==revision_)return out;
        }
        if(owner_&&host.revision==revision_){
            // Repeated reads neither renew evidence nor report vanished keys.
            // A changed local registry can invalidate evidence even without
            // a new host revision. It cannot establish a new confirmation.
            out.stable_missing=retain(missing_,out.missing_humans);
            out.stable_extra=retain(extra_,out.extra_humans);
            out.stable_displaced=retain(displaced_,out.displaced_humans);
            return out;
        }
        if(owner_&&host.revision-revision_!=1){missing_.clear();extra_.clear();displaced_.clear();}
        out.stable_missing=advance(missing_,out.missing_humans);
        out.stable_extra=advance(extra_,out.extra_humans);
        out.stable_displaced=advance(displaced_,out.displaced_humans);
        owner_=host.owner;revision_=host.revision;scope_=c.scope;
        g0_=c.guid0;g1_=c.guid1;vertices_=c.vertices;at_=now;return out;
    }
};
inline std::string hud(const Report& r){
    if(!r.ready){
        if(!r.sample_ready)return " | Population: waiting for compatible snapshots";
        auto text=" | Population sampled: "+std::to_string(r.sample_matched)+" matched / "+
            std::to_string(r.sample_conflicts)+" conflicting / "+std::to_string(r.sample_ambiguous)+
            " ambiguous | sample-only H/G "+std::to_string(r.sample_host_only)+"/"+
            std::to_string(r.sample_guest_only)+" (not missing/extra)";
        text+=" | sampled faction diff/checked/unknown "+std::to_string(r.sample_faction_diff)+"/"+
            std::to_string(r.sample_faction_checked)+"/"+std::to_string(r.sample_faction_unknown)+
            " | task diff/checked "+std::to_string(r.sample_task_diff)+"/"+std::to_string(r.sample_task_checked);
        if(r.area_ready)text+=" | area summaries diff "+std::to_string(r.summary_mismatch);
        return text;
    }
    const auto& n=r.kinds[0];const auto& m=r.kinds[1];const auto& s=r.kinds[2];
    return " | NPC H/G "+std::to_string(n.host)+"/"+std::to_string(n.guest)+
        " missing "+std::to_string(n.missing)+" extra "+std::to_string(n.extra)+
        " ambiguous "+std::to_string(n.ambiguous)+
        " | stable NPC missing/extra/displaced "+std::to_string(r.stable_missing)+"/"+
        std::to_string(r.stable_extra)+"/"+std::to_string(r.stable_displaced)+
        " | on other map H/G "+std::to_string(r.host_here_guest_elsewhere)+"/"+
        std::to_string(r.guest_here_host_elsewhere)+
        " | Mutants missing/extra "+std::to_string(m.missing)+"/"+std::to_string(m.extra)+
        " | Squads missing/extra "+std::to_string(s.missing)+"/"+std::to_string(s.extra)+
        " links "+std::to_string(r.squad_mismatch)+
        " graph diff "+std::to_string(r.graph_mismatch)+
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
