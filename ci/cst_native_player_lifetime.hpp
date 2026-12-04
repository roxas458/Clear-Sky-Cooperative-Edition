#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cmath>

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
    std::size_t desired_count()const{return active_.size();}
    std::size_t native_count()const{
        std::size_t n=0;
        for(const auto& item:active_)if(item.second.handle.id!=no_object)++n;
        return n;
    }
};
}
