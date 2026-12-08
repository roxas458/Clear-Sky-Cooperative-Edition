#pragma once
// Diagnostics use stable identities, never transient native IDs or proximity.
// A mismatch is NOT permission to create or remove a character.
#include "csce_native_npc.hpp"
namespace csce_shared {
using csce_native::Entity;
inline std::string key(const Entity& e){
    const auto& d=e.detail;
    if(!d.present||d.section=="-"||(!d.story&&d.name=="-"))return {};
    return e.level+"|"+e.kind+"|"+d.section+"|"+
        (d.story?"s:"+std::to_string(d.story):"n:"+d.name);
}
struct Slot{unsigned count=0;const Entity* row=nullptr;};
using Index=std::map<std::string,Slot>;
inline void add(Index& out,const Entity& e,unsigned& unknown){
    const auto k=key(e);if(k.empty()){++unknown;return;}
    auto& slot=out[k];++slot.count;slot.row=&e;
}
struct Report{
    unsigned hosts=0,guests=0,matched=0,missing=0,extra=0,ambiguous=0;
    unsigned unknown=0,models=0,groups=0,life=0,scripted=0;
    std::string summary()const{
        return "NPC "+std::to_string(matched)+"/"+std::to_string(hosts)+
            " | missing "+std::to_string(missing)+" extra "+std::to_string(extra)+
            " ambiguous "+std::to_string(ambiguous);
    }
    std::string detail()const{
        return summary()+" | local "+std::to_string(guests)+" unknown "+std::to_string(unknown)+
            " models "+std::to_string(models)+" groups "+std::to_string(groups)+
            " life "+std::to_string(life)+" protected "+std::to_string(scripted);
    }
};
inline Report compare(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local){
    Report r;r.hosts=static_cast<unsigned>(remote.size());r.guests=static_cast<unsigned>(local.size());
    Index a,b;
    for(const auto& row:remote)add(a,row.second,r.unknown);
    for(const auto& row:local)add(b,row,r.unknown);
    for(const auto& row:a){
        const auto it=b.find(row.first);
        if(row.second.count!=1||(it!=b.end()&&it->second.count!=1)){++r.ambiguous;continue;}
        if(it==b.end()){++r.missing;continue;}
        const auto& h=*row.second.row;const auto& g=*it->second.row;
        if(h.detail.model=="-"||g.detail.model=="-"||h.detail.model!=g.detail.model){++r.models;continue;}
        if(h.group!=g.group){++r.groups;continue;}
        ++r.matched;
        if(h.alive!=g.alive)++r.life;
        if(h.detail.story||g.detail.story||h.detail.flags||g.detail.flags)++r.scripted;
    }
    for(const auto& row:b)if(!a.count(row.first)){
        if(row.second.count!=1)++r.ambiguous;else ++r.extra;
    }
    return r;
}
}
