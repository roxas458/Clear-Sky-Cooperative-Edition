#ifndef CST_ZONE_MAILBOX_HPP
#define CST_ZONE_MAILBOX_HPP
#include "csce_zone_census.hpp"
#include <mutex>
namespace csce_zone {
// Only plain values cross between ALife scheduler and render/network frame.
// All native registry traversal and mutations occur on the ALife update thread.
struct Mailbox {
    std::mutex mutex;
    int role=0;
    bool reconcile=false,entities=false;
    uint64_t generation=0,request_epoch=0;
    Clock::time_point refreshed{},captured{},authority_deadline{};
    std::string map,latest,authority_report;
    Snapshot remote;
    unsigned corrected=0;
    void configure(int r,const std::string& m,bool enabled,const Snapshot& snap,bool entity_enabled=false,Clock::time_point deadline=(Clock::time_point::max)()){
        std::lock_guard<std::mutex> l(mutex);
        if(role!=r||map!=m||reconcile!=enabled||entities!=entity_enabled||remote.owner!=snap.owner||
           (remote.owner&&snap.owner&&(remote.census.scope!=snap.census.scope||snap.revision<remote.revision))){
            ++generation;latest.clear();authority_report.clear();captured={};corrected=0;
        }
        if(role!=r||map!=m||reconcile!=enabled||entities!=entity_enabled||
           remote.owner!=snap.owner){
            ++request_epoch;latest.clear();authority_report.clear();corrected=0;
        }
        role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;authority_deadline=deadline;refreshed=Clock::now();
    }
    void reset(){std::lock_guard<std::mutex> l(mutex);++generation;++request_epoch;role=0;entities=false;map.clear();latest.clear();authority_report.clear();captured={};refreshed={};remote={};corrected=0;}
    struct Request {int role=0;bool reconcile=false;uint64_t gen=0;std::string map;Snapshot remote;bool entities=false;Clock::time_point authority_deadline{};uint64_t epoch=0;};
    Request request(){
        std::lock_guard<std::mutex> l(mutex);
        auto now=Clock::now();
        if(!role||now-refreshed>std::chrono::seconds(3)||now-captured<std::chrono::milliseconds(1250))return {};
        captured=now;
        if(reconcile&&now>authority_deadline)return {};
        return {role,reconcile,generation,map,remote,entities,authority_deadline,request_epoch};
    }
    bool still_current(const Request& r){
        std::lock_guard<std::mutex> l(mutex);
        return generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&reconcile==r.reconcile&&entities==r.entities&&(!r.reconcile||(Clock::now()<=authority_deadline&&Clock::now()<=r.authority_deadline))&&Clock::now()-refreshed<std::chrono::seconds(3)
            &&remote.owner==r.remote.owner&&remote.revision==r.remote.revision;
    }
    void publish(const Request& r,std::string s,unsigned count,std::string report={}){
        std::lock_guard<std::mutex> l(mutex);
        if(generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&
           reconcile==r.reconcile&&entities==r.entities&&
           (!r.reconcile||(remote.owner==r.remote.owner&&remote.revision==r.remote.revision&&
             Clock::now()<=authority_deadline&&Clock::now()<=r.authority_deadline))){latest=std::move(s);corrected=count;authority_report=std::move(report);}
    }
    std::string report(){
        std::lock_guard<std::mutex> l(mutex);
        if(Clock::now()-captured>std::chrono::seconds(3))return {};
        return authority_report;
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
