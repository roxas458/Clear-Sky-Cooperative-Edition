#ifndef CST_ZONE_MAILBOX_HPP
#define CST_ZONE_MAILBOX_HPP
#include "cst_zone_census.hpp"
#include <mutex>
namespace cst_zone {
// Only plain values cross between ALife scheduler and render/network frame.
// All native registry traversal and mutations occur on the ALife update thread.
struct Mailbox {
    std::mutex mutex;
    int role=0;
    bool reconcile=false;
    uint64_t generation=0;
    Clock::time_point refreshed{},captured{};
    std::string map,latest;
    Snapshot remote;
    unsigned corrected=0;
    void configure(int r,const std::string& m,bool enabled,const Snapshot& snap){
        std::lock_guard<std::mutex> l(mutex);
        if(role!=r||map!=m){++generation;latest.clear();captured={};corrected=0;}
        role=r;map=m;reconcile=enabled;remote=snap;refreshed=Clock::now();
    }
    void reset(){std::lock_guard<std::mutex> l(mutex);++generation;role=0;map.clear();latest.clear();captured={};refreshed={};remote={};corrected=0;}
    struct Request {int role=0;bool reconcile=false;uint64_t gen=0;std::string map;Snapshot remote;};
    Request request(){
        std::lock_guard<std::mutex> l(mutex);
        auto now=Clock::now();
        if(!role||now-refreshed>std::chrono::seconds(3)||now-captured<std::chrono::milliseconds(1250))return {};
        captured=now;
        return {role,reconcile,generation,map,remote};
    }
    bool still_current(const Request& r){
        std::lock_guard<std::mutex> l(mutex);
        return generation==r.gen&&role==r.role&&map==r.map&&reconcile==r.reconcile&&Clock::now()-refreshed<std::chrono::seconds(3)
            &&remote.owner==r.remote.owner&&remote.revision==r.remote.revision;
    }
    void publish(const Request& r,std::string s,unsigned count){
        std::lock_guard<std::mutex> l(mutex);
        if(generation==r.gen&&role==r.role&&map==r.map){latest=std::move(s);corrected=count;}
    }
    std::pair<std::string,unsigned> get(){
        std::lock_guard<std::mutex> l(mutex);
        if(Clock::now()-captured>std::chrono::seconds(3))return {};
        auto result=std::make_pair(std::move(latest),corrected);latest.clear();return result;
    }
};
inline Mailbox mailbox;
}
#endif
