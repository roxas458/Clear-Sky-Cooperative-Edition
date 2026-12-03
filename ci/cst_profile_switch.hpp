#pragma once
#include <array>
#include <cstddef>
#include <string>

namespace cst_profile {
enum class Role { Normal, LanHost, LanGuest, Invalid };
inline Role role(const std::string& value){
    if(value=="normal")return Role::Normal;
    if(value=="lan_host")return Role::LanHost;
    if(value=="lan_guest")return Role::LanGuest;
    return Role::Invalid;
}
inline const char* name(Role r){
    switch(r){
    case Role::Normal:return "normal";
    case Role::LanHost:return "lan_host";
    case Role::LanGuest:return "lan_guest";
    default:return "invalid";
    }
}
enum class Alias:std::size_t { Root, Saves, Logs, Screenshots, Count };
constexpr std::size_t count=static_cast<std::size_t>(Alias::Count);
using Paths=std::array<std::string,count>;
inline constexpr std::array<const char*,count> aliases={
    "$app_data_root$","$game_saves$","$logs$","$screenshots$"
};
// All strings supplied by the platform adapter must be canonical, absolute,
// case-normalized directories without a trailing separator.
inline Paths expected(const std::string& base){
    if(base.empty())return {};
    return {base,base+"/savedgames",base+"/logs",base+"/screenshots"};
}
inline bool valid(const Paths& actual,const Paths& wanted){
    if(wanted[0].empty()||wanted!=expected(wanted[0]))return false;
    return actual==wanted;
}
enum class Result { Switched, AlreadyCurrent, Busy, Unsupported, Invalid, ApplyFailed, RollbackFailed };
// A future adapter must own both profile locks, prove that all file consumers
// are quiescent, and invalidate dependent caches. No production adapter is
// permitted to enable remount until those requirements have been audited.
template<class Adapter>
Result transition(Adapter& io,const Paths& from,const Paths& to){
    if(!valid(from,from)||!valid(to,to))return Result::Invalid;
    if(!io.quiescent())return Result::Busy;
    if(!io.owns_both())return Result::Busy;
    if(!io.supported())return Result::Unsupported;
    if(!valid(io.snapshot(),from))return Result::Invalid;
    if(from==to)return Result::AlreadyCurrent;
    // The transaction backend must not publish the new profile to gameplay
    // before every alias and its caches have been verified.
    for(std::size_t i=0;i<count;++i){
        if(!io.assign(static_cast<Alias>(i),to[i])){
            return io.restore(from)&&valid(io.snapshot(),from)?Result::ApplyFailed:Result::RollbackFailed;
        }
    }
    if(!io.refresh()||!valid(io.snapshot(),to)){
        return io.restore(from)&&valid(io.snapshot(),from)?Result::ApplyFailed:Result::RollbackFailed;
    }
    return Result::Switched;
}
}
