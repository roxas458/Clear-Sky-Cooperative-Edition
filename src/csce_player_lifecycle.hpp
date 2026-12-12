#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <algorithm>
#include <set>
namespace csce_player_life {
// Bindings are allocated monotonically by one server session. Keep recent
// identities even when a peer disappears from the visible pose list.
struct Observation {
    std::uint64_t binding=0,incarnation=0;
    unsigned alive=0;
    std::string map;
};
class History {
    std::map<unsigned,Observation> latest_;
    std::uint64_t retired_floor_=0;
public:
    void clear(){latest_.clear();retired_floor_=0;}
    // Fast path for stable identities. Any mismatch still goes through the
    // transactional validation below, including legacy and malformed rows.
    bool matches(unsigned id,std::uint64_t binding,std::uint64_t incarnation,
                 unsigned alive,const std::string& map)const{
        auto i=latest_.find(id);
        if(i==latest_.end())return false;
        const auto& p=i->second;
        return p.binding==binding&&p.incarnation==incarnation&&p.alive==alive&&p.map==map;
    }
    bool accept(unsigned id,std::uint64_t binding,std::uint64_t incarnation,
                unsigned alive,const std::string& map,
                const std::set<unsigned>& present={}){
        constexpr std::uint64_t max_identity=9007199254740991ULL;
        if(!id||alive>1||map.empty()||(!binding!=!incarnation)||
           binding>max_identity||incarnation>max_identity)return false;
        // Legacy/unbound rows are handled by existing visibility rules.
        if(!binding)return true;
        const auto old=latest_.find(id);
        if(old!=latest_.end()){
            const auto& p=old->second;
            if(binding<p.binding||incarnation<p.incarnation)return false;
            if(binding==p.binding)
                return incarnation==p.incarnation&&alive==p.alive&&map==p.map;
        }else if(binding<=retired_floor_)return false;
        latest_[id]={binding,incarnation,alive,map};
        // Never retire a still-present peer merely because other players
        // have reconnected many times. Protect the entire incoming snapshot.
        if(latest_.size()>256){
            auto oldest=latest_.end();
            for(auto it=latest_.begin();it!=latest_.end();++it){
                if(it->first==id||present.count(it->first))continue;
                if(oldest==latest_.end()||it->second.binding<oldest->second.binding)oldest=it;
            }
            // Managed snapshots have at most four players. Reject an
            // impossible over-capacity protected set without keeping it.
            if(oldest==latest_.end()){latest_.erase(id);return false;}
            retired_floor_=(std::max)(retired_floor_,oldest->second.binding);
            latest_.erase(oldest);
        }
        return true;
    }
};
}
