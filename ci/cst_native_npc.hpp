#ifndef CST_NATIVE_NPC_HPP_INCLUDED
#define CST_NATIVE_NPC_HPP_INCLUDED
// Pure matching and reconciliation policy for real, already spawned NPCs.
// Never use the runtime object ID as cross-save identity.
#include "cst_world_adapter.hpp"
#include <cmath>
#include <map>
#include <vector>
namespace cst_native {
using Entity=cst_adapter::Entity;
inline bool identity(const Entity& a,const Entity& b) {
    return a.level==b.level&&a.kind==b.kind&&a.group==b.group&&
        a.detail.present&&b.detail.present&&
        cst_detail::same_identity(a.detail,b.detail)&&
        a.detail.model!="-"&&a.detail.model==b.detail.model;
}
struct Step {float x=0,y=0,z=0;};
inline bool step(const Entity& local,const Entity& host,Step& out) {
    if(!identity(local,host)||!local.alive||!host.alive||
       !cst_adapter::valid(local)||!cst_adapter::valid(host))return false;
    const float dx=host.x-local.x,dy=host.y-local.y,dz=host.z-local.z;
    const float d=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(!std::isfinite(d)||d<.45f||d>6.f||std::abs(dy)>.6f)return false;
    const float k=std::min(1.f,.8f/d);
    out={local.x+dx*k,local.y+dy*k,local.z+dz*k};return true;
}
struct Match {unsigned host_id=0,local_id=0;};
inline std::vector<Match> match(const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local) {
    std::vector<Match> out;
    for(const auto& row:remote){
        const Entity& host=row.second;
        if(!host.alive||!host.detail.present)continue;
        // Ambiguity is measured across all loaded characters including dead ones.
        // Never select the nearest candidate to disambiguate identity.
        unsigned remote_count=0,local_count=0,local_id=0;
        bool alive=false;
        for(const auto& other:remote)if(identity(host,other.second))++remote_count;
        for(const auto& other:local)if(identity(host,other)){
            ++local_count;local_id=other.id;alive=other.alive!=0;
        }
        if(remote_count==1&&local_count==1&&alive&&local_id)out.push_back({row.first,local_id});
    }
    return out;
}
struct Gate {
    unsigned owner=0;uint64_t revision=0;
    std::string map;
    bool seen=false;
    void clear(){owner=0;revision=0;map.clear();seen=false;}
    bool accept(unsigned h,uint64_t r,const std::string& m){
        if(!h||!cst_adapter::token(m)||m=="-"){clear();return false;}
        if(!r)return false;
        if(seen&&h==owner&&m==map&&r<=revision)return false;
        owner=h;map=m;revision=r;seen=true;return true;
    }
};
}
#endif
