#pragma once
// Presentation only: no native object IDs, inventory writes or pickup grants.
#include "cst_dynamic_world.hpp"
#include <map>
#include <set>
#include <vector>
#include <algorithm>
#include <cmath>

namespace cst_world_items {
using Row=cst_dynamic::Row;
using Clock=cst_dynamic::Clock;
constexpr unsigned preview_limit=24;
constexpr float radius=30.f;
inline bool candidate(const Row& r){
    return cst_dynamic::valid(r)&&cst_dynamic::moving(r)&&!r.story&&
        r.section!="-"&&r.name!="-";
}
inline float distance(const Row& r,float x,float y,float z){
    const float dx=r.x-x,dy=r.y-y,dz=r.z-z;
    return dx*dx+dy*dy+dz*dz;
}
inline bool local_collision(const cst_dynamic::World& local,const Row& r){
    for(const auto& q:local.rows)
        if(cst_dynamic::moving(q)&&(q.name==r.name||
           (q.section==r.section&&cst_dynamic::distance2(q,r)<=2.25f)))
            return true;
    return false;
}
struct View {
    unsigned owner=0;
    uint64_t revision=0;
    std::string map;
    Clock::time_point at{};
    std::map<std::string,Row> previous,shown;
    void clear(){owner=0;revision=0;map.clear();at={};previous.clear();shown.clear();}
    const std::map<std::string,Row>& update(const cst_dynamic::Snapshot& host,
        const cst_dynamic::World& local,float x,float y,float z,Clock::time_point now=Clock::now()){
        // A partial host snapshot can prove presence, not deletion. On any
        // uncertainty withdraw only our disposable visuals, never real items.
        if(!host.host||!host.revision||host.age_ms>3000||host.world.map=="-"||
           host.world.map!=local.map||!local.complete||!cst_dynamic::valid(local)||
           !cst_dynamic::valid(host.world)||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)){
            clear();return shown;
        }
        if(owner!=host.host||map!=host.world.map||now<at||
           (owner&&now-at>std::chrono::seconds(4)))clear();
        if(owner&&host.revision<revision){clear();return shown;}
        const bool fresh=host.revision!=revision;
        if(!fresh&&now-at>std::chrono::seconds(3)){clear();return shown;}
        cst_dynamic::Index index(host.world);
        std::map<std::string,unsigned> names;
        for(const auto& r:host.world.rows)++names[r.name];
        std::map<std::string,Row> current;
        std::vector<std::pair<std::string,Row>> ready;
        for(const auto& entry:index.unique){
            const auto& r=*entry.second;
            if(!candidate(r)||names[r.name]!=1||distance(r,x,y,z)>radius*radius||
               local_collision(local,r))continue;
            current.emplace(entry.first,r);
            const auto& baseline=fresh?previous:shown;
            const auto old=baseline.find(entry.first);
            if(old!=baseline.end()&&old->second.id==r.id){
                // A cached revision cannot authorize a new position.
                ready.emplace_back(entry.first,fresh?r:old->second);
            }
        }
        std::sort(ready.begin(),ready.end(),[&](const auto& a,const auto& b){
            const auto da=distance(a.second,x,y,z),db=distance(b.second,x,y,z);
            return da==db?a.first<b.first:da<db;
        });
        shown.clear();
        for(const auto& r:ready){
            if(shown.size()>=preview_limit)break;
            shown.emplace(r);
        }
        if(fresh){previous=std::move(current);owner=host.host;map=host.world.map;revision=host.revision;at=now;}
        return shown;
    }
};
}
