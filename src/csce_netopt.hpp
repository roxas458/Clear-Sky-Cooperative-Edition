#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <utility>
#include <algorithm>
namespace csce_netopt {
// Exact byte comparison; no hash collisions and no interpretation of
// revisions from unrelated subsystems. Both caches are connection-local.
inline constexpr std::array<const char*,6> reads{
    "WORLD","ZONEREAD","STORYREAD","INTERREAD","PARTYREAD","COOPREAD"
};
inline int index(const std::string& command){
    for(unsigned i=0;i<reads.size();++i)if(command==reads[i])return int(i);
    return -1;
}
inline bool expected(int i,const std::string& reply){
    static constexpr std::array<const char*,6> tags{
        "WORLD ","ZONE ","STORY ","INTER ","PARTY ","COOP "
    };
    return i>=0&&unsigned(i)<tags.size()&&reply.rfind(tags[i],0)==0&&reply.size()<4u*1024u*1024u;
}
// Version 2 uses one bounded byte splice against the preceding response
// for the same read on the same connection. No application commands are
// reconstructed or replayed. A sequence identifies the exact baseline.
constexpr size_t max_snapshot=4u*1024u*1024u;
// Preserve the 0.24.0 memory bound for negotiated server baselines.
inline constexpr std::size_t server_entry_limit=1024u*1024u;
inline void release(std::string& value){std::string().swap(value);}
inline bool decimal(const std::string& s,size_t& pos,uint64_t& value){
    const auto end=s.find(' ',pos);
    if(end==std::string::npos||end==pos||end-pos>20)return false;
    value=0;
    for(size_t i=pos;i<end;++i){
        if(s[i]<'0'||s[i]>'9')return false;
        const unsigned digit=static_cast<unsigned>(s[i]-'0');
        if(value>(UINT64_MAX-digit)/10)return false;
        value=value*10+digit;
    }
    pos=end+1;return true;
}
// Non-cryptographic integrity check for accidental baseline mismatch.
inline uint64_t fingerprint(const std::string& value){
    uint64_t hash=14695981039346656037ULL;
    for(unsigned char c:value){hash^=c;hash*=1099511628211ULL;}
    return hash;
}
inline std::string splice(const std::string& old,const std::string& next,uint64_t generation){
    if(old.empty()||!generation||next.size()<64)return {};
    const auto n=std::min(old.size(),next.size());
    size_t prefix=0,suffix=0;
    while(prefix<n&&old[prefix]==next[prefix])++prefix;
    while(suffix<n-prefix&&old[old.size()-1-suffix]==next[next.size()-1-suffix])++suffix;
    auto delta="NETDELTA "+std::to_string(generation)+" "+std::to_string(old.size())+" "+
        std::to_string(prefix)+" "+std::to_string(suffix)+" "+std::to_string(next.size())+" "+
        std::to_string(fingerprint(old))+" "+std::to_string(fingerprint(next))+" "+
        next.substr(prefix,next.size()-prefix-suffix)+"#";
    return delta.size()+32<next.size()?std::move(delta):std::string{};
}
inline bool expand(const std::string& old,const std::string& wire,uint64_t generation,std::string& out){
    if(old.empty()||wire.rfind("NETDELTA ",0)!=0)return false;
    size_t pos=9;uint64_t gen=0,base=0,prefix=0,suffix=0,size=0,base_hash=0,next_hash=0;
    if(!decimal(wire,pos,gen)||!decimal(wire,pos,base)||!decimal(wire,pos,prefix)||
       !decimal(wire,pos,suffix)||!decimal(wire,pos,size)||!decimal(wire,pos,base_hash)||
       !decimal(wire,pos,next_hash)||gen!=generation||!gen||
       base!=old.size()||size>=max_snapshot||prefix>base||suffix>base-prefix||
       prefix>size||suffix>size-prefix||pos>=wire.size()||wire.back()!='#'||
       wire.size()-pos-1!=size-prefix-suffix||fingerprint(old)!=base_hash)return false;
    auto decoded=old.substr(0,static_cast<size_t>(prefix))+
        wire.substr(pos,wire.size()-pos-1)+old.substr(old.size()-static_cast<size_t>(suffix));
    if(fingerprint(decoded)!=next_hash)return false;
    out=std::move(decoded);return true;
}
struct Cache {
    std::array<std::string,reads.size()> entries;
    std::array<uint64_t,reads.size()> generation{};
    void clear(){for(auto& e:entries)release(e);generation.fill(0);}
    std::string encode(int i,const std::string& reply,bool delta=false){
        if(i<0||unsigned(i)>=entries.size())return reply;
        auto& old=entries[i];auto& gen=generation[i];
        if(!expected(i,reply)||reply.size()>server_entry_limit){release(old);gen=0;return reply;}
        if(!old.empty()&&old==reply)return "NETSAME";
        auto patch=delta&&gen!=UINT64_MAX?splice(old,reply,gen):std::string{};
        old=reply;gen=gen==UINT64_MAX?1:gen+1;
        return patch.empty()?reply:std::move(patch);
    }
    bool decode(int i,std::string& reply,bool delta=false){
        if(i<0||unsigned(i)>=entries.size())return false;
        auto& old=entries[i];auto& gen=generation[i];
        if(reply=="NETSAME"){
            if(old.empty())return false;
            reply=old;return true;
        }
        if(reply.rfind("NETDELTA ",0)==0){
            std::string expanded;
            if(!delta||!expand(old,reply,gen,expanded)||!expected(i,expanded)||expanded.size()>server_entry_limit){
                release(old);gen=0;return false;
            }
            reply=std::move(expanded);
        }
        // V2 peers must reset the sequence on oversized full replies just
        // like the server. V1 still accepts older servers' larger baselines.
        if(expected(i,reply)&&(!delta||reply.size()<=server_entry_limit)){
            old=reply;gen=gen==UINT64_MAX?1:gen+1;
        }else {release(old);gen=0;}
        return true;
    }
};
// Acknowledge only idempotent native inventory observations. Never apply
// this policy to transfers, checkpoints, quest actions, or movement.
class InventoryPacer {
public:
    using Clock=std::chrono::steady_clock;
private:
    std::string acknowledged_;
    Clock::time_point at_{};
public:
    void clear(){acknowledged_.clear();at_={};}
    bool due(const std::string& command,Clock::time_point now)const{
        return command.rfind("NATIVEINVPUT ",0)==0&&
            (acknowledged_.empty()||command!=acknowledged_||now<at_||
             now-at_>=std::chrono::seconds(2));
    }
    void acknowledge(const std::string& command,const std::string& reply,Clock::time_point now){
        if(command.rfind("NATIVEINVPUT ",0)!=0||reply!="OK NATIVEINV"||command.size()>16384){
            clear();return;
        }
        acknowledged_=command;at_=now;
    }
};
// Select the oldest due bulk job. At most one of three bulk jobs executes
// in a player-pose pass; older due work is never displaced by a newer job.
template<class Time>
int choose_bulk(Time now,const std::array<Time,3>& due){
    int selected=-1;
    for(int i=0;i<3;++i)
        if(due[i]<=now&&(selected<0||due[i]<due[selected]))selected=i;
    return selected;
}
inline unsigned sleep_ms(unsigned elapsed){
    // Target a 50 ms loop in ideal conditions. A slow RPC is not followed
    // by a full additional 35 ms sleep; keep a small yield to avoid spinning.
    return elapsed>=45?5:50-elapsed;
}
inline uint64_t update_rtt(uint64_t old,uint64_t sample){
    return old?(old*7+sample)/8:sample;
}
}
