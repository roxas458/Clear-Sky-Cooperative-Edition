#pragma once
// Portable render-state reconciler. Never creates or modifies a gameplay entity.
#include "csce_world_adapter.hpp"
namespace csce_npc {
struct Pose { csce_adapter::Entity entity; float yaw=0; unsigned motion=0; };
struct Track { Pose from,to; double start=0,duration=0; };
inline float distance(const csce_adapter::Entity& a,const csce_adapter::Entity& b) {
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z; return std::sqrt(x*x+y*y+z*z);
}
inline Pose sample(const Track& t,double now) {
    Pose p=t.to;
    if(t.duration<=0) return p;
    const float k=static_cast<float>(std::clamp((now-t.start)/t.duration,0.,1.));
    p.entity.x=t.from.entity.x+(p.entity.x-t.from.entity.x)*k;
    p.entity.y=t.from.entity.y+(p.entity.y-t.from.entity.y)*k;
    p.entity.z=t.from.entity.z+(p.entity.z-t.from.entity.z)*k;
    p.yaw=std::remainder(t.from.yaw+std::remainder(p.yaw-t.from.yaw,6.28318530718f)*k,6.28318530718f);
    if(k>=1.f) p.motion=0;
    return p;
}
class Tracks {
    unsigned owner=0; uint64_t revision=0; std::string level;
    double received=-1;
    std::map<unsigned,Track> tracks;
public:
    void clear(){owner=0;revision=0;level.clear();received=-1;tracks.clear();}
    bool update(const csce_adapter::Replica& r,double now) {
        if(!std::isfinite(now)) return false;
        if(!r.owner){clear();return false;}
        if(owner!=r.owner||level!=r.level) clear();
        if(received>=0&&r.revision<=revision) return false; // polling same snapshot is not fresh data
        const bool continuous=received>=0&&now>=received&&now-received<=5.;
        const double interval=continuous?std::clamp(now-received,0.25,2.):1.;
        std::map<unsigned,Track> next;
        for(const auto& kv:r.records) {
            const auto& e=kv.second;
            if(!e.alive) continue; // no guessed corpse animation or ragdoll
            Pose p{e,e.detail.present?e.detail.yaw:0.f,0}; Track t{p,p,now,0};
            auto old=tracks.find(kv.first);
            // The serial is local to the publishing host. Never interpolate
            // from an earlier occupant of the same native object ID.
            if(continuous&&old!=tracks.end()&&old->second.to.entity.kind==e.kind&&
               old->second.to.entity.group==e.group&&
               old->second.to.entity.detail.present==e.detail.present&&
               old->second.to.entity.detail.instance==e.detail.instance&&
               (!e.detail.present||csce_detail::same_identity(old->second.to.entity.detail,e.detail))){
                const auto& prev=old->second.to;
                const auto from=sample(old->second,now);
                const float dx=e.x-prev.entity.x,dz=e.z-prev.entity.z;
                const float horizontal=std::sqrt(dx*dx+dz*dz);
                p.yaw=e.detail.present?e.detail.yaw:(horizontal>0.05f?std::atan2(dx,dz):prev.yaw);
                if(distance(from.entity,e)<=15.f) {
                    const double speed=horizontal/interval;
                    p.motion=speed>3.0?2u:speed>0.15?1u:0u;
                    t={from,p,now,interval};
                } else t={p,p,now,0}; // jump directly after discontinuity
            }
            next.emplace(kv.first,std::move(t));
        }
        tracks=std::move(next);owner=r.owner;revision=r.revision;level=r.level;received=now;return true;
    }
    std::vector<Pose> visible(const std::string& map,double now) const {
        std::vector<Pose> out;
        if(!std::isfinite(now)||received<0||now<received||now-received>5.||map!=level) return out;
        out.reserve(tracks.size());
        for(const auto& kv:tracks) out.push_back(sample(kv.second,now));
        return out;
    }
};
// Conservative preview suppression: same local ID OR nearby same-kind object.
// This is not a permanent object identity mapping.
inline bool suppressed(const Pose& p,const std::vector<csce_adapter::Entity>& local) {
    for(const auto& e:local) if(e.level==p.entity.level) {
        if(p.entity.detail.present) {
            if(e.kind!=p.entity.kind)continue;
            if(csce_detail::same_identity(e.detail,p.entity.detail))return true;
            if(e.detail.present&&e.detail.section!="-"&&e.detail.section==p.entity.detail.section&&distance(e,p.entity)<=3.f)return true;
        } else if(e.id==p.entity.id||(e.kind==p.entity.kind&&distance(e,p.entity)<=3.f))return true;
    }
    return false;
}
}
