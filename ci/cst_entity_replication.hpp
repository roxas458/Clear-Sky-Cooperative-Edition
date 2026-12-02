#pragma once
#include "cst_zone_census.hpp"
#include <map>
#include <set>
#include <string>
namespace cst_entity {
// Only the existing offline free-movement subset is eligible. No raw
// coordinates, story objects, squad members or online mutations.
inline bool candidate(const cst_zone::Row& r,const std::string& scope){
    if(!cst_zone::valid(r)||!r.free_movement||r.kind!="mutant"||
       r.level==scope||r.name=="unknown"||r.team==255)return false;
    // The local native factory uses section + zero-padded numeric ID for
    // dynamically spawned names. Reject arbitrary scripted names.
    if(r.name.rfind(r.section,0)!=0)return false;
    const auto suffix=r.name.substr(r.section.size());
    return suffix.size()>=4&&suffix.size()<=5&&suffix.find_first_not_of("0123456789")==std::string::npos;
}
inline bool same(const cst_zone::Row& a,const cst_zone::Row& b){
    return cst_zone::key(a)==cst_zone::key(b)&&a.graph==b.graph&&a.level==b.level&&a.team==b.team;
}
struct Decisions {
    std::map<std::string,cst_zone::Row> create;
    std::set<std::string> withdraw;
};
class Tracker {
    unsigned owner=0;uint64_t revision=0,g0=0,g1=0;
    std::string scope;
    std::map<std::string,cst_zone::Row> previous;
    std::map<std::string,unsigned> absent;
    std::set<std::string> issued;
public:
    void clear(){owner=0;revision=g0=g1=0;scope.clear();previous.clear();absent.clear();issued.clear();}
    Decisions update(const cst_zone::Census& local,const cst_zone::Snapshot& host,
                     const std::set<std::string>& owned){
        Decisions out;
        const auto& remote=host.census;
        if(!host.owner||!host.revision||!local.complete||!remote.complete||
           !cst_zone::valid(local)||!cst_zone::valid(remote)||!cst_zone::compatible(local,remote)||
           local.scope!=remote.scope){clear();return out;}
        if(owner!=host.owner||scope!=remote.scope||g0!=remote.guid0||g1!=remote.guid1)clear();
        if(owner&&host.revision<=revision)return out;
        const bool consecutive=owner&&host.revision-revision==1;
        if(!consecutive){previous.clear();absent.clear();}
        std::map<std::string,cst_zone::Row> rows;
        std::set<std::string> names,local_keys;
        // Ambiguity anywhere makes a complete sample unsuitable for mutation.
        for(const auto& r:remote.rows)
            if(!rows.emplace(cst_zone::key(r),r).second||!names.insert(r.name).second){clear();return out;}
        names.clear();
        for(const auto& r:local.rows)
            if(!local_keys.insert(cst_zone::key(r)).second||!names.insert(r.name).second){clear();return out;}
        for(const auto& item:rows){
            const auto& key=item.first;const auto& r=item.second;
            if(!candidate(r,local.scope)||local_keys.count(key)||names.count(r.name)||owned.count(key)||issued.count(key))continue;
            const auto prior=previous.find(key);
            if(prior!=previous.end()&&candidate(prior->second,local.scope)&&same(prior->second,r))
                out.create.emplace(key,r);
        }
        // Absence is not a destruction event. Only allow withdrawal of
        // locally created replicas after three consecutive complete misses.
        // Never withdraw an original object or one explicitly present dead.
        for(const auto& key:owned){
            if(rows.count(key)){absent.erase(key);continue;}
            if(++absent[key]>=3)out.withdraw.insert(key);
        }
        previous=std::move(rows);owner=host.owner;revision=host.revision;scope=remote.scope;
        g0=remote.guid0;g1=remote.guid1;return out;
    }
    void mark_created(const std::string& key){issued.insert(key);}
};
}
