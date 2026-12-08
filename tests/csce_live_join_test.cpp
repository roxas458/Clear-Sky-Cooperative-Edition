#include "../src/csce_pre_session.hpp"
#include <cassert>
#include <iostream>
using namespace csce_pre;
int main(){
    Room room;room.configure("Host",3);
    const auto now=Clock::now();
    unsigned guest=0,other=0;View view;
    assert(room.join_live(guest,"Guest",1,0,1,true,now)=="ERR live_unavailable");
    assert(room.join_live(guest,"host",1,4,1,true,now)=="ERR live_unavailable");
    assert(room.join_live(guest,"Guest",1,4,1,false,now)=="ERR live_unavailable");
    assert(room.join_live(guest,"Guest",1,4,3,true,now)=="ERR pre_full");
    assert(decode(room.join_live(guest,"Guest",1,4,1,true,now),view));
    assert(view.released&&view.host==0&&view.member(guest)->ready);
    assert(room.join_live(other,"Other",1,4,1,true,now)=="ERR live_busy");
    assert(room.admission("Other","",now)=="ERR handoff_reserved");
    assert(room.admission("Host","",now).empty());
    assert(room.live_context("Guest",1,4,true,now));
    assert(!room.live_context("Guest",1,5,true,now));
    assert(!room.live_context("Guest",2,4,true,now));
    assert(!room.live_context("Guest",1,4,false,now));
    auto request=[&](const char* op){
        return room.request(guest,std::string(op)+" "+std::to_string(view.revision),now);
    };
    assert(decode(request("PREENTER"),view));
    assert(decode(request("PRECOMMIT"),view));
    std::string ticket;assert(decode_ticket(request("PRETICKET"),ticket));
    assert(room.admission("Guest",ticket,now)=="ERR handoff_invalid");
    assert(room.authorize_transfer(guest,"Guest",ticket,now));
    assert(!room.authorize_transfer(guest,"Other",ticket,now));
    assert(!room.wait_first(guest,"Guest",ticket,now));
    assert(room.seal_first(guest,"Guest",ticket,now));
    room.leave(guest);
    assert(room.admission("Guest",ticket,now).empty());
    assert(!room.live_context("Guest",1,5,true,now));
    assert(room.live_context("Guest",1,4,true,now));
    room.consume("Guest",ticket);
    assert(room.admission("Guest",ticket,now)=="ERR handoff_invalid");
    assert(room.idle(now));
    assert(decode(room.join_live(other,"Other",1,5,2,true,now),view));
    room.leave(other);
    assert(room.idle(now));
    // A disconnected unsealed reservation must not survive.
    unsigned next=0;
    assert(decode(room.join_live(next,"Next",1,5,2,true,now),view));
    assert(decode(room.request(next,"PREENTER "+std::to_string(view.revision),now),view));
    assert(decode(room.request(next,"PRECOMMIT "+std::to_string(view.revision),now),view));
    assert(decode_ticket(room.request(next,"PRETICKET "+std::to_string(view.revision),now),ticket));
    room.leave(next);
    assert(room.admission("Next",ticket,now)=="ERR handoff_invalid"&&room.idle(now));
    // Even a peer that polls forever cannot hold an unused seat forever.
    unsigned stale=0;
    assert(decode(room.join_live(stale,"Stale",1,5,2,true,now),view));
    for(unsigned sec=5;sec<60;sec+=5)
        assert(decode(room.request(stale,"PREREAD",now+std::chrono::seconds(sec)),view));
    assert(room.request(stale,"PREREAD",now+std::chrono::seconds(60))=="ERR pre_member");
    assert(room.idle(now+std::chrono::seconds(60)));
    // A prepared but unconsumed ticket has its own non-renewable deadline.
    const auto start=now+std::chrono::seconds(61);
    unsigned expired=0;
    assert(decode(room.join_live(expired,"Expired",1,5,2,true,start),view));
    auto prepare=[&](const char* op){
        return room.request(expired,std::string(op)+" "+std::to_string(view.revision),start);
    };
    assert(decode(prepare("PREENTER"),view));
    assert(decode(prepare("PRECOMMIT"),view));
    assert(decode_ticket(prepare("PRETICKET"),ticket));
    for(unsigned sec=5;sec<120;sec+=5)
        assert(room.authorize_transfer(expired,"Expired",ticket,start+std::chrono::seconds(sec)));
    assert(!room.authorize_transfer(expired,"Expired",ticket,start+ticket_duration));
    assert(room.idle(start+ticket_duration));
    // Cancellation frees the room even before the old control socket closes.
    unsigned cancelled=0;
    const auto cancel_at=start+ticket_duration;
    assert(decode(room.join_live(cancelled,"Cancel",1,5,2,true,cancel_at),view));
    assert(decode(room.request(cancelled,"PREABORT",cancel_at),view));
    assert(room.idle(cancel_at));
    std::cout<<"PASS active campaign reservation, checkpoint binding, sealing, cancellation and hard expiry\n";
}
