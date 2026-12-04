#include "../src/cst_pre_session.hpp"
#include <cassert>
#include <iostream>
using namespace cst_pre;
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
    std::cout<<"PASS active campaign reservation, checkpoint binding, sealing and cancellation\n";
}
