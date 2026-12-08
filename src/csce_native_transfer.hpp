#pragma once
#include "csce_actor_registry.hpp"
#include "csce_give_delivery.hpp"
// Read-only native item-transfer preflight. The observation is NOT escrow,
// ownership or permission to create/remove a game item. Native serialization,
// both clients' acknowledgements and durable recovery must precede mutation.
namespace csce_native_transfer {
inline std::string preview(const csce_actor_registry::Registry& registry,
    unsigned from,unsigned to,uint64_t from_binding,uint64_t to_binding,
    uint64_t revision,unsigned item,bool close,csce_actor_registry::Clock::time_point now){
    const auto* sender=registry.current(from,now);
    const auto* recipient=registry.current(to,now);
    if(!from||!to||from==to||!sender||!recipient||!sender->alive||!recipient->alive||
        sender->map!=recipient->map||sender->binding!=from_binding||recipient->binding!=to_binding)
        return "ERR native_give_identity";
    if(!close)return "ERR native_give_distance";
    const auto* source=registry.inventory_record(from,now);
    const auto* target=registry.inventory_record(to,now);
    if(!source||!target||!source->snapshot.complete||!target->snapshot.complete||
        !source->snapshot.equipment_observed||!target->snapshot.equipment_observed)
        return "ERR native_give_inventory";
    if(!revision||revision!=source->revision)return "ERR native_give_revision";
    const auto it=source->snapshot.items.find(item);
    if(it==source->snapshot.items.end())return "ERR native_give_item";
    if(source->snapshot.active==item||source->snapshot.outfit==item)return "ERR native_give_equipped";
    const auto& row=it->second;
    std::ostringstream out;
    out<<"NATIVEGIVECHECK 1 "<<to<<' '<<to_binding<<' '<<from_binding<<' '<<revision<<' '<<item<<' '
        <<row.section<<' '<<row.condition;
    return out.str();
}

// Negotiation only: approval is not delivery, escrow, or a mutation permit.
// A sender has one bounded request per live binding. Retain its nonce
// watermark even after cancellation/expiry, until the binding is retired.
enum class Phase { Pending, Approved, Declined, Cancelled, Expired, Invalidated, Queued, Delivered };
inline const char* phase_name(Phase p){
    switch(p){
    case Phase::Pending:return "pending";
    case Phase::Approved:return "approved";
    case Phase::Declined:return "declined";
    case Phase::Cancelled:return "cancelled";
    case Phase::Expired:return "expired";
    case Phase::Queued:return "queued";
    case Phase::Delivered:return "delivered";
    default:return "invalidated";
    }
}
inline bool live(Phase p){return p==Phase::Pending||p==Phase::Approved;}
using Clock=csce_actor_registry::Clock;
struct Request {
    unsigned from=0,to=0,item=0;
    uint64_t from_binding=0,to_binding=0,revision=0,nonce=0;
    csce_native_inventory::Item observation;
    Phase phase=Phase::Pending;
    Clock::time_point deadline{};
    csce_delivery::Item payload;
    unsigned transaction=0;
    bool direct=false;
};
class Book {
    std::map<unsigned,Request> rows_;
    static bool bound(const csce_actor_registry::Registry& registry,
        unsigned id,uint64_t binding,Clock::time_point now){
        const auto* actor=registry.current(id,now);
        return actor&&actor->alive&&actor->binding==binding;
    }
    static bool same_request(const Request& a,const Request& b){
        return a.from==b.from&&a.to==b.to&&a.item==b.item&&a.from_binding==b.from_binding&&
            a.to_binding==b.to_binding&&a.revision==b.revision&&a.nonce==b.nonce&&a.payload==b.payload&&a.direct==b.direct;
    }
    static void write(std::ostream& out,const Request& r){
        out<<r.from<<' '<<r.from_binding<<' '<<r.to<<' '<<r.to_binding<<' '
           <<r.nonce<<' '<<r.revision<<' '<<r.item<<' '<<(r.phase==Phase::Pending&&r.payload.valid()?"offered":phase_name(r.phase))<<' '
           <<r.observation.section<<' '<<r.observation.condition;
    }
    static std::string response(const Request& r){
        std::ostringstream out;out<<"NATIVEGIVESTATE 1 ";write(out,r);return out.str();
    }
    // Legacy acceptance and explicit direct-send use the same durable journal.
    template<class Journal,class Slot,class Ready>
    std::string queue_native(const csce_actor_registry::Registry& registry,Request& r,
        Clock::time_point now,Journal& journal,Slot slot,Ready ready){
        if(r.transaction){
            if(journal.delivered(r.transaction))r.phase=Phase::Delivered;
            return response(r);
        }
        if(r.phase!=Phase::Pending)return "ERR native_give_not_pending";
        if(!ready(r.from,r.from_binding)||!ready(r.to,r.to_binding))return "ERR native_give_clients_not_ready";
        const auto* target=registry.inventory_record(r.to,now);
        if(!target||target->snapshot.total>=csce_native_inventory::limit)return "ERR native_give_inventory_full";
        const auto started=journal.begin(slot(r.from),slot(r.to),r.item,r.payload);
        if(started!="OK")return started;
        r.phase=Phase::Queued;r.transaction=journal.count();
        return response(r);
    }
public:
    template<class Nearby> void refresh(const csce_actor_registry::Registry& registry,
        Nearby nearby,Clock::time_point now){
        for(auto it=rows_.begin();it!=rows_.end();){
            auto& r=it->second;
            if(!bound(registry,r.from,r.from_binding,now)){
                it=rows_.erase(it);continue;
            }
            if(live(r.phase)){
                if(now>=r.deadline)r.phase=Phase::Expired;
                else if(preview(registry,r.from,r.to,r.from_binding,r.to_binding,r.revision,
                    r.item,nearby(r.from,r.to),now).rfind("NATIVEGIVECHECK 1 ",0)!=0)
                    r.phase=Phase::Invalidated;
            }
            ++it;
        }
    }
    template<class Nearby> std::string request(const csce_actor_registry::Registry& registry,
        Request r,Nearby nearby,Clock::time_point now){
        refresh(registry,nearby,now);
        if(!r.nonce||r.nonce>csce_actor_registry::max_incarnation)return "ERR native_give_nonce";
        if(!bound(registry,r.from,r.from_binding,now))return "ERR native_give_identity";
        auto old=rows_.find(r.from);
        if(old!=rows_.end()){
            if(r.nonce==old->second.nonce)
                return same_request(r,old->second)?response(old->second):"ERR native_give_nonce_conflict";
            if(r.nonce<old->second.nonce)return "ERR native_give_nonce_stale";
            if(live(old->second.phase)||old->second.phase==Phase::Queued)return "ERR native_give_busy";
        }
        const auto checked=preview(registry,r.from,r.to,r.from_binding,r.to_binding,
            r.revision,r.item,nearby(r.from,r.to),now);
        if(checked.rfind("NATIVEGIVECHECK 1 ",0)!=0)return checked;
        if(old==rows_.end()&&rows_.size()>=csce_actor_registry::limit)return "ERR native_give_capacity";
        const auto* source=registry.inventory_record(r.from,now);
        r.observation=source->snapshot.items.at(r.item);
        r.phase=Phase::Pending;r.deadline=now+std::chrono::seconds(30);
        rows_[r.from]=r;return response(r);
    }
    template<class Nearby> std::string decide(const csce_actor_registry::Registry& registry,
        unsigned caller,unsigned from,uint64_t binding,uint64_t nonce,const std::string& action,
        Nearby nearby,Clock::time_point now){
        refresh(registry,nearby,now);
        const auto it=rows_.find(from);
        if(it==rows_.end()||it->second.from_binding!=binding||it->second.nonce!=nonce)
            return "ERR native_give_missing";
        auto& r=it->second;
        const bool sender=caller==r.from&&bound(registry,caller,r.from_binding,now);
        const bool recipient=caller==r.to&&bound(registry,caller,r.to_binding,now);
        if(!sender&&!recipient)return "ERR native_give_identity";
        if(action=="status")return response(r);
        if(action=="accept"||action=="decline"){
            if(!recipient)return "ERR native_give_recipient";
            const Phase wanted=action=="accept"?Phase::Approved:Phase::Declined;
            if(r.phase==wanted)return response(r);
            if(r.phase!=Phase::Pending)return "ERR native_give_not_pending";
            r.phase=wanted;
            if(wanted==Phase::Approved)r.deadline=now+std::chrono::seconds(10);
        }else if(action=="cancel"){
            if(r.phase==Phase::Cancelled)return response(r);
            if(!live(r.phase))return "ERR native_give_not_pending";
            r.phase=Phase::Cancelled;
        }else return "ERR native_give_action";
        return response(r);
    }
    template<class Journal,class Nearby,class Slot,class Ready>
    std::string decide_native(const csce_actor_registry::Registry& registry,unsigned caller,unsigned from,
        uint64_t binding,uint64_t nonce,const std::string& action,Nearby nearby,Clock::time_point now,
        Journal& journal,Slot slot,Ready ready){
        auto result=decide(registry,caller,from,binding,nonce,"status",nearby,now);
        if(result.rfind("NATIVEGIVESTATE 1 ",0)!=0)return result;
        auto it=rows_.find(from);
        if(it==rows_.end())return result;
        auto& r=it->second;
        if(action!="accept"||!r.payload.valid())return decide(registry,caller,from,binding,nonce,action,nearby,now);
        if(caller!=r.to)return "ERR native_give_recipient";
        if(r.direct)return "ERR native_give_not_pending";
        return queue_native(registry,r,now,journal,slot,ready);
    }
    template<class Journal,class Nearby,class Slot,class Ready>
    std::string request_direct(const csce_actor_registry::Registry& registry,
        Request r,Nearby nearby,Clock::time_point now,Journal& journal,Slot slot,Ready ready){
        if(!r.payload.valid())return "ERR native_give_item";
        r.direct=true;
        const auto checked=request(registry,r,nearby,now);
        if(checked.rfind("NATIVEGIVESTATE 1 ",0)!=0)return checked;
        auto& current=rows_.at(r.from);
        const auto result=queue_native(registry,current,now,journal,slot,ready);
        // Failed direct sends must not silently become offers waiting for F8.
        if(result.rfind("ERR ",0)==0&&current.phase==Phase::Pending)
            current.phase=Phase::Invalidated;
        return result;
    }
    template<class Journal> void receipts(const Journal& journal){
        for(auto& row:rows_)if(row.second.phase==Phase::Queued&&journal.delivered(row.second.transaction))
            row.second.phase=Phase::Delivered;
    }
    template<class Nearby> std::string inbox(const csce_actor_registry::Registry& registry,
        unsigned caller,Nearby nearby,Clock::time_point now){
        refresh(registry,nearby,now);
        const auto* actor=registry.current(caller,now);
        if(!actor||!actor->alive)return "ERR native_give_identity";
        std::ostringstream payload;unsigned count=0;
        for(const auto& item:rows_){
            const auto& r=item.second;
            if((r.from==caller&&r.from_binding==actor->binding)||
               (r.to==caller&&r.to_binding==actor->binding)){
                ++count;payload<<" | ";write(payload,r);
            }
        }
        return "NATIVEGIVEINBOX 1 "+std::to_string(count)+payload.str();
    }
};
}
