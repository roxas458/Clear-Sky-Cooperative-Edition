#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <utility>
namespace cst_netopt {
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
// A server retains at most 6 MiB of payload baselines per negotiated socket.
inline constexpr std::size_t server_entry_limit=1024u*1024u;
inline void release(std::string& value){std::string().swap(value);}
struct Cache {
    std::array<std::string,reads.size()> entries;
    void clear(){for(auto& e:entries)release(e);}
    std::string encode(int i,const std::string& reply){
        if(!expected(i,reply)||reply.size()>server_entry_limit){if(i>=0&&unsigned(i)<entries.size())release(entries[i]);return reply;}
        auto& old=entries[i];
        if(!old.empty()&&old==reply)return "NETSAME";
        old=reply;return reply;
    }
    bool decode(int i,std::string& reply){
        if(i<0||unsigned(i)>=entries.size())return false;
        auto& old=entries[i];
        if(reply=="NETSAME"){
            if(old.empty())return false;
            reply=old;return true;
        }
        // Keep accepting legacy servers that cache larger replies under NETCAPS 1.
        if(expected(i,reply))old=reply;else release(old);
        return true;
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
