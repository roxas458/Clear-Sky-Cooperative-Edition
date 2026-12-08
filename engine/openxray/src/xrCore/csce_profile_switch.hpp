#pragma once
#include <array>
#include <cstddef>
#include <string>

namespace csce_profile {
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
// Validate the generated LTX before releasing the staged worker. A custom
// profile that redirects saves/logs/screenshots elsewhere is not supported.
inline std::string trim(std::string s){
    const auto first=s.find_first_not_of(" \t\r");
    if(first==std::string::npos)return {};
    return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}
inline std::string lower(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
    return s;
}
inline std::string folder(std::string s){
    s=lower(trim(s));
    for(auto& c:s)if(c=='\\')c='/';
    while(!s.empty()&&s.back()=='/')s.pop_back();
    return s;
}
inline bool isolated_ltx(const std::string& data,Role r){
    if(r!=Role::LanHost&&r!=Role::LanGuest)return false;
    std::array<unsigned,count> seen{};
    const std::array<std::string,count> roots={"$fs_root$","$app_data_root$","$app_data_root$","$app_data_root$"};
    const std::array<std::string,count> folders={std::string("cst_profiles/")+name(r),"savedgames","logs","screenshots"};
    std::size_t pos=0;
    while(pos<data.size()){
        const auto end=data.find('\n',pos);
        auto line=data.substr(pos,end==std::string::npos?std::string::npos:end-pos);
        pos=end==std::string::npos?data.size():end+1;
        const auto comment=line.find(';');
        if(comment!=std::string::npos)line.resize(comment);
        const auto eq=line.find('=');
        if(eq==std::string::npos)continue;
        const auto key=lower(trim(line.substr(0,eq)));
        for(std::size_t i=0;i<count;++i){
            if(key!=aliases[i])continue;
            if(++seen[i]!=1||(i!=0&&!seen[0]))return false;
            std::array<std::string,4> fields;
            std::size_t start=eq+1;
            for(std::size_t j=0;j<4;++j){
                const auto sep=line.find('|',start);
                if(j<3&&sep==std::string::npos)return false;
                fields[j]=trim(line.substr(start,sep==std::string::npos?std::string::npos:sep-start));
                start=sep==std::string::npos?line.size():sep+1;
            }
            if(lower(fields[0])!="true"||lower(fields[1])!="false"||
               lower(fields[2])!=roots[i]||folder(fields[3])!=folders[i])return false;
        }
    }
    for(auto n:seen)if(n!=1)return false;
    return true;
}
enum class Result { Switched, AlreadyCurrent, Busy, Unsupported, Invalid, ApplyFailed, RollbackFailed, RecoveryRequired };
// A private remount is not equivalent to a live engine transition. Each
// consumer must explicitly attest readiness before a session may switch.
struct TransitionReadiness {
    bool no_level=false, main_thread=false, both_locks=false;
    bool file_jobs_idle=false, save_cache_ready=false, settings_ready=false;
    bool log_ready=false, network_idle=false;
    bool ready() const noexcept {
        return no_level&&main_thread&&both_locks&&file_jobs_idle&&save_cache_ready&&settings_ready&&log_ready&&network_idle;
    }
};
// A future adapter must own both profile locks, prove that all file consumers
// are quiescent, and invalidate dependent caches. No production adapter is
// permitted to enable remount until those requirements have been audited.
template<class Adapter>
Result transition(Adapter& io,const Paths& from,const Paths& to){
    if(!valid(from,from)||!valid(to,to))return Result::Invalid;
    if(from!=to&&(from[0].rfind(to[0]+"/",0)==0||to[0].rfind(from[0]+"/",0)==0))return Result::Invalid;
    if(!io.quiescent())return Result::Busy;
    if(!io.owns_both())return Result::Busy;
    if(!io.supported())return Result::Unsupported;
    try { if(!valid(io.snapshot(),from))return Result::Invalid; }
    catch(...) { return Result::Invalid; }
    if(from==to)return Result::AlreadyCurrent;
    // The transaction backend must not publish the new profile to gameplay
    // before every alias and its caches have been verified.
    const auto rollback=[&]() noexcept {
        try{
            return io.restore(from)&&valid(io.snapshot(),from)?Result::ApplyFailed:Result::RollbackFailed;
        }catch(...){return Result::RollbackFailed;}
    };
    try{
        for(std::size_t i=0;i<count;++i)
            if(!io.assign(static_cast<Alias>(i),to[i]))return rollback();
        if(!io.refresh()||!valid(io.snapshot(),to)||!io.quiescent()||!io.owns_both())return rollback();
        return Result::Switched;
    }catch(...){return rollback();}
}

// Main-thread-only coordinator. A failed rollback poisons this instance;
// no automatic retry, publication or normal gameplay is allowed afterward.
// Production code must still supply real quiescence, locks and consumers.
class SessionTransition {
    bool in_progress_=false,recovery_=false;
public:
    bool recovery_required() const noexcept { return recovery_; }
    template<class Adapter>
    Result run(Adapter& io,const Paths& from,const Paths& to,const TransitionReadiness& readiness){
        if(recovery_)return Result::RecoveryRequired;
        if(in_progress_||!readiness.ready())return Result::Busy;
        in_progress_=true;
        Result result=Result::RecoveryRequired;
        try { result=transition(io,from,to); } catch(...) { result=Result::RecoveryRequired; }
        in_progress_=false;
        if(result==Result::RollbackFailed||result==Result::RecoveryRequired)recovery_=true;
        return result;
    }
};
}
