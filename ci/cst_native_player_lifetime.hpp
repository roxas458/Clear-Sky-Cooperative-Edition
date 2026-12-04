#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cmath>
#include <chrono>
#include <algorithm>

namespace cst_native_player {
constexpr unsigned no_object=65535;
struct Peer {
    unsigned connection=0;
    std::uint64_t binding=0,incarnation=0;
};
inline bool valid(const Peer& p){
    constexpr std::uint64_t maximum=9007199254740991ULL;
    return p.connection&&p.binding&&p.incarnation&&p.binding<=maximum&&p.incarnation<=maximum;
}
inline bool same(const Peer& a,const Peer& b){
    return a.connection==b.connection&&a.binding==b.binding&&a.incarnation==b.incarnation;
}
// The engine object carries this peer identity independently of its local
// allocator ID. Never reuse an object for another incarnation.
class Identity {
    Peer peer_{};
public:
    bool bind(const Peer& p){
        if(!valid(p)||valid(peer_))return false;
        peer_=p;return true;
    }
    bool matches(const Peer& p)const{return valid(peer_)&&same(peer_,p);}
    void clear(){peer_={};}
};
// Frame-rate independent smoothing of observed remote transforms. Do not
// predict through walls or infer a floor from the receiving client's world.
struct Transform {float x=0,y=0,z=0,yaw=0;};
inline bool valid_transform(const Transform& p){
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::isfinite(p.yaw)&&
        std::abs(p.x)<=100000.f&&std::abs(p.y)<=100000.f&&std::abs(p.z)<=100000.f&&std::abs(p.yaw)<=100.f;
}
class MotionFilter {
public:
    using Clock=std::chrono::steady_clock;
private:
    bool ready_=false;
    Transform current_{};
    Clock::time_point last_{};
    static constexpr float tau=6.283185307179586f;
public:
    void clear(){ready_=false;current_={};last_={};}
    const Transform& current()const{return current_;}
    bool update(const Transform& target,Clock::time_point now=Clock::now(),bool exact_height=false){
        if(!valid_transform(target)||(ready_&&now<last_))return false;
        const float dx=target.x-current_.x,dy=target.y-current_.y,dz=target.z-current_.z;
        const float dt=ready_?std::chrono::duration<float>(now-last_).count():0.f;
        // A new actor, long frame gap or large discontinuity is a rebase,
        // not an interpolated walk through the intervening geometry.
        if(!ready_||dt>.35f||dx*dx+dz*dz>9.f||std::abs(dy)>.85f){
            current_=target;current_.yaw=std::remainder(target.yaw,tau);
        }else{
            const float a=1.f-std::exp(-dt/.08f);
            const float av=1.f-std::exp(-dt/.025f);
            current_.x+=dx*a;current_.y=exact_height?target.y:current_.y+dy*av;current_.z+=dz*a;
            current_.yaw=std::remainder(current_.yaw+
                std::remainder(target.yaw-current_.yaw,tau)*a,tau);
            if(std::abs(target.x-current_.x)<.005f)current_.x=target.x;
            if(std::abs(target.y-current_.y)<.005f)current_.y=target.y;
            if(std::abs(target.z-current_.z)<.005f)current_.z=target.z;
            if(std::abs(std::remainder(target.yaw-current_.yaw,tau))<.005f)
                current_.yaw=std::remainder(target.yaw,tau);
        }
        ready_=true;last_=now;return true;
    }
};
// Local presentation freshness is not a new network acknowledgement.
class Fresh {
public:
    using Clock=std::chrono::steady_clock;
private:
    bool observed_=false;
    Clock::time_point at_{};
public:
    void clear(){observed_=false;at_={};}
    void observe(Clock::time_point now=Clock::now()){observed_=true;at_=now;}
    bool current(Clock::time_point now=Clock::now())const{
        return observed_&&now>=at_&&now-at_<=std::chrono::seconds(1);
    }
};
struct Handle {
    unsigned id=no_object;
    std::uintptr_t instance=0; // local object identity, never sent over the wire
    std::uint64_t ticket=0; // process-unique local allocator reservation
};
struct Entry {
    Peer peer;
    Handle handle;
};
// Engine-main-thread lifetime bookkeeping. Network IDs and local object IDs
// are deliberately separate. The native factory attaches a checked local
// handle; this class does not allocate or destroy engine objects.
class Registry {
    std::map<unsigned,Entry> active_;
    std::vector<Handle> retired_;
    std::string scope_;
    void retire(const Entry& e){
        if(e.handle.id!=no_object&&e.handle.instance&&e.handle.ticket)retired_.push_back(e.handle);
    }
public:
    void clear(){
        for(const auto& item:active_)retire(item.second);
        active_.clear();scope_.clear();
    }
    bool update(const std::string& scope,const std::vector<Peer>& peers){
        if(scope.empty()||peers.size()>3){clear();return false;}
        std::set<unsigned> ids;std::set<std::uint64_t> bindings;
        for(const auto& p:peers)if(!valid(p)||!ids.insert(p.connection).second||
            !bindings.insert(p.binding).second){clear();return false;}
        if(scope!=scope_){clear();scope_=scope;}
        std::map<unsigned,Entry> next;
        for(const auto& p:peers){
            const auto it=active_.find(p.connection);
            if(it!=active_.end()&&same(it->second.peer,p))next.emplace(p.connection,it->second);
            else next.emplace(p.connection,Entry{p,{}});
        }
        for(const auto& item:active_){
            const auto it=next.find(item.first);
            if(it==next.end()||!same(item.second.peer,it->second.peer))retire(item.second);
        }
        active_=std::move(next);return true;
    }
    bool contains(const Peer& p)const{
        auto it=active_.find(p.connection);
        return it!=active_.end()&&same(it->second.peer,p);
    }
    Handle handle(const Peer& p)const{
        auto it=active_.find(p.connection);
        return it!=active_.end()&&same(it->second.peer,p)?it->second.handle:Handle{};
    }
    bool detach(const Peer& p,Handle h){
        if(!contains(p))return false;
        auto& e=active_.at(p.connection);
        if(h.id==no_object||!h.instance||e.handle.id!=h.id||e.handle.instance!=h.instance||!h.ticket||e.handle.ticket!=h.ticket)return false;
        retire(e);e.handle={};return true;
    }
    // Caller must verify that the engine allocated this exact object and
    // that it belongs to the dedicated remote-player factory.
    bool attach(const Peer& p,Handle h,unsigned local_actor_id){
        if(!contains(p)||h.id>=no_object||h.id==local_actor_id||!h.instance||!h.ticket)return false;
        auto& e=active_.at(p.connection);
        if(e.handle.id!=no_object)return false;
        for(const auto& item:active_)
            if(item.second.handle.id==h.id||item.second.handle.instance==h.instance||item.second.handle.ticket==h.ticket)return false;
        for(const auto& old:retired_)if(old.id==h.id||old.instance==h.instance||old.ticket==h.ticket)return false;
        e.handle=h;return true;
    }
    // A caller must confirm net_Find(id) still equals instance before
    // releasing a retired object; a recycled engine ID is not ownership.
    std::vector<Handle> take_retired(){
        auto out=std::move(retired_);retired_.clear();return out;
    }
    const std::map<unsigned,Entry>& entries()const{return active_;}
    std::size_t desired_count()const{return active_.size();}
    std::size_t native_count()const{
        std::size_t n=0;
        for(const auto& item:active_)if(item.second.handle.id!=no_object)++n;
        return n;
    }
};
}
