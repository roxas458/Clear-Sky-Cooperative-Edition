#include "csce_player_equipment.hpp"
#include "csce_player_lifecycle.hpp"
#pragma once
#include <cmath>
#include <map>
#include <deque>
#include <sstream>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
namespace csce {
struct Pose { unsigned id; std::string name, level; float x,y,z; float yaw=0; unsigned motion=0, outfit=0; std::string faction="-"; unsigned alive=1; uint64_t binding=0,incarnation=0; std::string appearance="-"; };
inline bool token(const std::string& s) {
    if(s.empty() || s.size()>48) return false;
    for(char c:s) if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')) return false;
    return true;
}
inline bool coord(float x) { return std::isfinite(x) && std::abs(x)<=100000; }
inline bool valid_pose(float yaw,unsigned motion,unsigned outfit) { return std::isfinite(yaw)&&std::abs(yaw)<=3.141593f&&motion<=6&&outfit<=3; }
inline float angle_delta(float a,float b) { return std::remainder(b-a,6.28318530718f); }
inline bool replica_number(const std::string& token,uint64_t& value){
    if(token.empty()||token.size()>20||token.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{value=std::stoull(token);return value<=9007199254740991ULL;}catch(...){return false;}
}
inline bool parse(const std::string& line, std::vector<Pose>& output,bool require_replica=false,bool require_appearance=false) {
    std::istringstream segments(line); std::string part, word; unsigned host;
    if(!std::getline(segments,part,'|')) return false;
    std::istringstream head(part); head.imbue(std::locale::classic());
    if(!(head>>word>>host)||word!="STATE"||(head>>word)) return false;
    std::vector<Pose> result;
    while(std::getline(segments,part,'|')) {
        std::istringstream in(part); in.imbue(std::locale::classic());
        if(!(in>>word)) return false;
        if(word=="F") { std::string key; int flag; if(!(in>>key>>flag)||!token(key)||(flag!=0&&flag!=1)||(in>>word)) return false; continue; }
        Pose p{};bool has_replica=false,has_appearance=false;
        if(word!="P"||!(in>>p.id>>p.name>>p.level>>p.x>>p.y>>p.z)||!p.id||!token(p.name)||!token(p.level)||!coord(p.x)||!coord(p.y)||!coord(p.z)||result.size()>=4) return false;
        in>>std::ws;
        if(!in.eof()) {
            if(!(in>>p.yaw>>p.motion>>p.outfit)||!valid_pose(p.yaw,p.motion,p.outfit))return false;
            in>>std::ws;
            if(!in.eof()){
                if(!(in>>p.faction>>p.alive)||!token(p.faction)||p.alive>1)return false;
                in>>std::ws;
                if(!in.eof()){
                    std::string binding,incarnation;
                    if(!(in>>binding>>incarnation)||!replica_number(binding,p.binding)||
                       !replica_number(incarnation,p.incarnation)||(!p.binding!=!p.incarnation))return false;
                    has_replica=true;in>>std::ws;
                    if(!in.eof()){
                        if(!(in>>p.appearance)||!csce_equipment::valid_presentation(p.appearance)||(in>>word))return false;
                        has_appearance=true;
                    }
                }
            }
        }
        if((require_replica&&!has_replica)||(require_appearance&&!has_appearance))return false;
        for(const auto& other:result)
            if(other.id==p.id||(p.binding&&other.binding==p.binding))return false;
        result.push_back(p);
    }
    output=std::move(result); return true;
}
// Included from remote_players.hpp inside namespace csce.
// Buffer received poses; never interpolate across identity/map/model changes.
struct TimedPose { Pose pose; double time; };
struct Track {
    std::deque<TimedPose> samples;
    mutable double playhead=-1, last_render=-1;
    double interval=.10, jitter=.03, delay=.22;
};
class Players {
    std::map<unsigned,Track> tracks;
    csce_player_life::History life_history;
    double received=-1;
    static Pose interpolate(const Pose& a,const Pose& b,float k) {
        Pose p=k>=.5f?b:a;
        p.x=a.x+(b.x-a.x)*k;p.y=a.y+(b.y-a.y)*k;p.z=a.z+(b.z-a.z)*k;
        p.yaw=std::remainder(a.yaw+angle_delta(a.yaw,b.yaw)*k,6.28318530718f);
        return p;
    }
    static Pose sample(const Track& t,double now) {
        // One monotonic, arrival-time playback clock. Never let the clock
        // run past the newest observation while the network is stalled.
        const auto& q=t.samples;
        const double goal=std::clamp(now-t.delay,q.front().time,q.back().time);
        if(t.playhead<0){
            t.playhead=goal;t.last_render=now;
        }else if(now>=t.last_render){
            const double dt=now-t.last_render;
            // Delay reductions and resumed delivery may require catch-up,
            // but must not jump the playhead. Repeated reads at the same
            // timestamp do not advance it. No speculative extrapolation.
            t.playhead=std::max(q.front().time,
                std::max(t.playhead,std::min(goal,t.playhead+1.25*dt)));
            t.last_render=now;
        }
        const double at=t.playhead;
        if(at<=q.front().time)return q.front().pose;
        for(size_t i=1;i<q.size();++i)if(at<=q[i].time){
            const auto& a=q[i-1];const auto& b=q[i];
            const auto dt=b.time-a.time;
            const auto k=dt>0?float(std::clamp((at-a.time)/dt,0.,1.)):1.f;
            return interpolate(a.pose,b.pose,k);
        }
        // Under a prolonged outage freeze at the newest known location,
        // rather than predicting movement through walls.
        return q.back().pose;
    }
    static bool continuous(const Pose& a,const Pose& b) {
        if(a.name!=b.name||a.level!=b.level||a.outfit!=b.outfit||a.alive!=b.alive||
           a.binding!=b.binding||a.incarnation!=b.incarnation)return false;
        // Appearance includes held items, attachments, torch, health and
        // view direction. Only the canonical mesh prefix is a model change.
        if(a.appearance.compare(0,a.appearance.find_first_of("@+%~"),
            b.appearance,0,b.appearance.find_first_of("@+%~"))!=0)return false;
        const float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
        return dx*dx+dy*dy+dz*dz<=100.f;
    }
public:
    void clear(){tracks.clear();life_history.clear();received=-1;}
    void update(const std::vector<Pose>& ps,unsigned self,double now){
        if(!std::isfinite(now)||(received>=0&&now<received))return;
        // Validate the entire snapshot before changing tracks or freshness.
        // Old generations must not evict an already respawned player.
        std::set<unsigned> present;
        bool stable=true;
        for(const auto& p:ps){
            if(p.id==self)continue;
            if(!present.insert(p.id).second)return;
            if(!life_history.matches(p.id,p.binding,p.incarnation,p.alive,p.level))stable=false;
        }
        // A session can remember 256 past participants. Only stage a copy
        // when an identity really changes, never for ordinary movement.
        if(!stable){
            auto proposed=life_history;
            for(const auto& p:ps)
                if(p.id!=self&&!proposed.accept(p.id,p.binding,p.incarnation,p.alive,p.level,present))return;
            life_history=std::move(proposed);
        }
        if(received>=0&&now-received>1.5)tracks.clear();
        for(auto it=tracks.begin();it!=tracks.end();){
            if(!present.count(it->first))it=tracks.erase(it);
            else ++it;
        }
        for(const auto& p:ps){
            if(p.id==self)continue;
            auto& t=tracks[p.id];
            if(!t.samples.empty()&&!continuous(t.samples.back().pose,p))t=Track{};
            if(!t.samples.empty()){
                auto gap=now-t.samples.back().time;
                if(gap>0){
                    const double error=std::abs(gap-t.interval);
                    t.interval+=.20*(gap-t.interval);
                    t.jitter+=.20*(error-t.jitter);
                    const double target=std::clamp(t.interval*1.35+t.jitter*2.0,.14,.65);
                    // Increase quickly enough to catch bursty RPCs, reduce
                    // slowly to avoid speeding up noticeably after a pause.
                    t.delay+=std::clamp(target-t.delay,-.008,.04);
                }else if(gap==0)t.samples.pop_back();
            }
            t.samples.push_back({p,now});
            // Retain the active interpolation bracket unless the hard
            // memory limit requires eviction.
            while(t.samples.size()>64||(t.samples.size()>2&&
                now-t.samples[1].time>1.4&&t.samples[1].time<=t.playhead))
                t.samples.pop_front();
        }
        received=now;
    }
    std::vector<Pose> visible(const std::string& level,double now) const{
        std::vector<Pose> result;
        if(!std::isfinite(now)||received<0||now-received>1.5)return result;
        for(const auto& kv:tracks)if(kv.second.samples.back().pose.level==level)
            result.push_back(sample(kv.second,now));
        return result;
    }
};

}
