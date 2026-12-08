#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <algorithm>
namespace cst_player_life {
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
    bool accept(unsigned id,std::uint64_t binding,std::uint64_t incarnation,
                unsigned alive,const std::string& map){
        if(!id||alive>1||map.empty()||(!binding!=!incarnation))return false;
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
        // Bound memory during long-running sessions with repeated joins.
        if(latest_.size()>256){
            const auto oldest=std::min_element(latest_.begin(),latest_.end(),
                [](const auto& a,const auto& b){return a.second.binding<b.second.binding;});
            retired_floor_=(std::max)(retired_floor_,oldest->second.binding);
            latest_.erase(oldest);
        }
        return true;
    }
};
}
