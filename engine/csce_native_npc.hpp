#ifndef CST_NATIVE_NPC_HPP_INCLUDED
#define CST_NATIVE_NPC_HPP_INCLUDED
// Pure matching and reconciliation policy for real, already spawned NPCs.
// Never use the runtime object ID as cross-save identity.
#include "csce_world_adapter.hpp"
#include <cmath>
#include <map>
#include <vector>
namespace csce_native {
using Entity=csce_adapter::Entity;
inline bool identity(const Entity& a,const Entity& b) {
    return a.level==b.level&&a.kind==b.kind&&a.group==b.group&&
        a.detail.present&&b.detail.present&&
        csce_detail::same_identity(a.detail,b.detail)&&
        a.detail.model!="-"&&a.detail.model==b.detail.model;
}
inline bool follow_goal(const Entity& local,const Entity& host) {
    if (!identity(local,host) || !local.alive || !host.alive || !local.detail.extended ||
        !host.detail.extended || host.detail.story || local.detail.flags || host.detail.flags ||
        !csce_adapter::valid(local) || !csce_adapter::valid(host)) return false;
    const float dx=local.x-host.x, dy=local.y-host.y, dz=local.z-host.z;
    const float d2=dx*dx+dy*dy+dz*dz;
    return std::isfinite(d2) && d2<=6400.f && std::abs(dy)<=3.f && (d2>2.25f || std::abs(dy)>.6f);
}
struct Step {float x=0,y=0,z=0;};
inline bool step(const Entity& local,const Entity& host,Step& out) {
    if(!identity(local,host)||!local.alive||!host.alive||
       !csce_adapter::valid(local)||!csce_adapter::valid(host))return false;
    const float dx=host.x-local.x,dy=host.y-local.y,dz=host.z-local.z;
    const float d=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(!std::isfinite(d)||d<.45f||d>6.f||std::abs(dy)>.6f)return false;
    const float k=std::min(1.f,.8f/d);
    out={local.x+dx*k,local.y+dy*k,local.z+dz*k};return true;
}
inline std::string identity_key(const Entity& e,bool group){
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
};
inline std::vector<Match> match(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local) {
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
struct Gate {
    unsigned owner=0;uint64_t revision=0;
    std::string map;
    bool seen=false;
    void clear(){owner=0;revision=0;map.clear();seen=false;}
    bool accept(unsigned h,uint64_t r,const std::string& m){
        if(!h||!csce_adapter::token(m)||m=="-"){clear();return false;}
        if(!r)return false;
        if(seen&&h==owner&&m==map&&r<=revision)return false;
        owner=h;map=m;revision=r;seen=true;return true;
    }
};
}
#endif
