#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace csce_remote_perf {
// Single validated value per native object; never return it for invalid input.
template<class T> class WireCache {
    bool ready_=false;
    std::string wire_;
    T value_{};
public:
    void clear(){ready_=false;wire_.clear();value_={};}
    template<class Parse>
    const T* read(std::string_view wire,Parse parse,bool& reused){
        reused=ready_&&std::string_view(wire_)==wire;
        if(reused)return &value_;
        std::string incoming(wire);
        T next{};
        if(!parse(incoming,next))return nullptr;
        wire_=std::move(incoming);value_=std::move(next);ready_=true;
        return &value_;
    }
};
// Desired attachment lists are bounded and validated by the wire parser.
// A set allocation is unnecessary, even when the equipment changes.
template<class List,class Map>
bool same_keys(const List& desired,const Map& existing){
    if(desired.size()!=existing.size())return false;
    for(const auto& row:existing)
        if(std::find(desired.begin(),desired.end(),row.first)==desired.end())return false;
    return true;
}
// Preserve exact bone updates for transitions and attachment transforms.
// Otherwise let the renderer's CalculateBones use its own update cadence.
inline bool force_bones(bool transition,bool torso_changed,bool equipped_before,
                        bool equipped_after,bool alive){
    return transition||torso_changed||equipped_before||equipped_after||!alive;
}
}
