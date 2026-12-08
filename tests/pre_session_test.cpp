#include "../src/csce_pre_session.hpp"
#include <cassert>
#include <iostream>
using namespace csce_pre;
int main(){
    // Exercise the real control-plane rate gate with a deterministic clock.
    // The wire scenario is paced separately, so the protection stays enabled.
    {
        Room rate_room;
        Connection connection(rate_room);
        const auto start=connection.window;
        for(unsigned i=0;i<12;++i)assert(connection.allow(start));
        assert(!connection.allow(start));
        assert(!connection.allow(start+std::chrono::milliseconds(999)));
        assert(connection.allow(start+std::chrono::seconds(1)));
        for(unsigned i=1;i<12;++i)assert(connection.allow(start+std::chrono::seconds(1)));
        assert(!connection.allow(start+std::chrono::seconds(1)));
        Connection paced(rate_room);
        const auto paced_start=paced.window;
        // A maximum-size transfer needs 256 chunks plus the control handshake.
        for(unsigned i=0;i<300;++i)
            assert(paced.allow(paced_start+std::chrono::milliseconds(110*i)));
    }
    Room r;r.configure("Host",2);unsigned h=0,g=0,x=0;View v;
    const auto now=Clock::now();
    assert(decode(r.join(g,"Guest",now),v)&&v.host==0);
    assert(r.join(x,"Other",now)=="ERR pre_full");
    assert(decode(r.join(h,"Host",now),v)&&v.host==h);
    auto cmd=[&](unsigned id,const std::string& verb){return r.request(id,verb+" "+std::to_string(v.revision),now);};
    assert(cmd(g,"PRESTART")=="ERR host_only");
    assert(cmd(h,"PRESTART")=="ERR pre_not_ready");
    auto stale=v.revision;
    assert(decode(r.request(h,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(r.request(g,"PREREADY "+std::to_string(stale)+" 1",now)=="ERR pre_revision");
    assert(decode(r.request(g,"PREREADY "+std::to_string(v.revision)+" 1",now),v)&&v.can_start());
    assert(decode(cmd(h,"PRESTART"),v)&&v.released);
    assert(r.join(x,"Other",now)=="ERR pre_released");
    assert(decode(cmd(h,"PREENTER"),v)&&v.member(h)->entered);
    assert(decode(cmd(h,"PRECOMMIT"),v));
    r.leave(h);assert(decode(r.request(g,"PREREAD",now),v)&&v.released&&v.host==0);
    assert(decode(cmd(g,"PREENTER"),v)&&v.member(g)->entered);
    r.leave(g);unsigned fresh=0;assert(decode(r.join(fresh,"Host",now),v)&&!v.released);
    assert(decode(r.request(fresh,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(r.request(fresh,"PRESTART "+std::to_string(v.revision),now),v)&&v.released);
    for(int sec=10;sec<=60;sec+=10)
        assert(decode(r.request(fresh,"PREREAD",now+std::chrono::seconds(sec)),v)&&v.released);
    assert(decode(r.request(fresh,"PREREAD",now+std::chrono::seconds(61)),v)&&!v.released);
    assert(decode(r.request(fresh,"PREREADY "+std::to_string(v.revision)+" 1",now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PRESTART "+std::to_string(v.revision),now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PREENTER "+std::to_string(v.revision),now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PREABORT",now+std::chrono::seconds(62)),v)&&!v.released&&!v.member(fresh)->entered);
    assert(!decode("PRELOBBY 1 1 1 1 0 4 1 1 Host 0 1",v));
    // A prepared-but-not-committed departure cancels release.
    Room p;p.configure("Host",2);unsigned a=0,b=0;
    assert(decode(p.join(a,"Host",now),v));
    assert(decode(p.join(b,"Guest",now),v));
    assert(decode(p.request(a,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(p.request(b,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(p.request(a,"PRESTART "+std::to_string(v.revision),now),v));
    assert(p.request(b,"PRECOMMIT "+std::to_string(v.revision),now)=="ERR pre_not_prepared");
    assert(decode(p.request(b,"PREENTER "+std::to_string(v.revision),now),v));
    p.leave(b);assert(decode(p.request(a,"PREREAD",now),v)&&!v.released);
    unsigned b2=0;assert(decode(p.join(b2,"Guest",now),v)&&b2!=b);
    assert(decode(p.request(a,"PREREAD",now+std::chrono::seconds(10)),v));
    assert(decode(p.request(a,"PREREAD",now+std::chrono::seconds(13)),v)&&v.members.size()==1);
    assert(p.request(b2,"PREREAD",now+std::chrono::seconds(13))=="ERR pre_member");
    unsigned b3=0;assert(decode(p.join(b3,"Guest",now+std::chrono::seconds(13)),v)&&b3!=b2);
    p.leave(b2);assert(decode(p.request(b3,"PREREAD",now+std::chrono::seconds(13)),v)&&v.members.size()==2);
    Room q;q.configure("Host",2);unsigned qh=0,qg=0;
    assert(q.idle(now));
    assert(decode(q.join(qh,"Host",now),v));
    assert(!q.idle(now));
    assert(q.admission("Other","",now)=="ERR handoff_reserved");
    assert(decode(q.join(qg,"Guest",now),v));
    auto issue=[&](unsigned who,const char* op){return q.request(who,std::string(op)+" "+std::to_string(v.revision),now);};
    assert(decode(q.request(qh,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(q.request(qg,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(issue(qh,"PRESTART"),v));
    assert(decode(issue(qh,"PREENTER"),v));
    assert(issue(qh,"PRETICKET")=="ERR pre_not_committed");
    assert(decode(issue(qh,"PRECOMMIT"),v));
    std::string ticket,again;
    assert(decode_ticket(issue(qh,"PRETICKET"),ticket));
    assert(decode_ticket(issue(qh,"PRETICKET"),again)&&ticket==again);
    assert(q.admission("Guest",ticket,now)=="ERR handoff_invalid");
    assert(q.admission("Host","",now)=="ERR handoff_reserved");
    q.leave(qh);
    assert(q.admission("Host",ticket,now).empty());
    q.consume("Host",ticket);
    assert(q.admission("Host",ticket,now)=="ERR handoff_invalid");
    assert(q.admission("Host","",now).empty());
    assert(q.admission("Other","",now)=="ERR handoff_reserved");
    assert(decode(q.request(qg,"PREREAD",now),v)&&v.released);
    assert(decode(issue(qg,"PREENTER"),v));
    assert(decode(issue(qg,"PRECOMMIT"),v));
    assert(decode_ticket(issue(qg,"PRETICKET"),ticket));
    q.leave(qg);
    assert(!q.idle(now)); // No connected members, but an unused ticket still protects the handoff.
    assert(q.admission("Other","",now)=="ERR handoff_reserved");
    assert(q.admission("Guest",ticket,now+ticket_duration)=="ERR handoff_invalid");
    assert(q.admission("Other","",now+ticket_duration).empty());
    assert(q.idle(now+ticket_duration));
    assert(!decode_ticket("TICKET1 invalid",again));
    // A guest waiting for first save keeps its original connection identity
    // beyond ordinary lobby release, but cannot enter gameplay before sealing.
    Room w;w.configure("Host",2);unsigned wh=0,wg=0;
    assert(decode(w.join(wh,"Host",now),v));
    assert(decode(w.join(wg,"Guest",now),v));
    assert(decode(w.request(wh,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(w.request(wg,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    auto wc=[&](unsigned who,const char* op){return w.request(who,std::string(op)+" "+std::to_string(v.revision),now);};
    assert(decode(wc(wh,"PRESTART"),v));
    assert(decode(wc(wg,"PREENTER"),v));
    assert(decode(wc(wg,"PRECOMMIT"),v));
    std::string wt;assert(decode_ticket(wc(wg,"PRETICKET"),wt));
    assert(!w.wait_first(wh,"Guest",wt,now));
    assert(w.wait_first(wg,"Guest",wt,now));
    assert(!w.wait_first(wg,"Guest",wt,now));
    assert(w.admission("Guest",wt,now)=="ERR handoff_invalid");
    w.leave(wh);
    for(int sec=10;sec<=130;sec+=10)
        assert(w.authorize_transfer(wg,"Guest",wt,now+std::chrono::seconds(sec)));
    const auto later=now+std::chrono::seconds(130);
    assert(!w.authorize_transfer(wg,"Host",wt,later));
    assert(w.seal_first(wg,"Guest",wt,later));
    assert(!w.seal_first(wg,"Guest",wt,later));
    w.leave(wg);
    assert(w.admission("Guest",wt,later).empty());
    w.consume("Guest",wt);
    assert(w.admission("Guest",wt,later)=="ERR handoff_invalid");

    std::cout<<"PASS pre-session leases, prepare/commit, single-use transfer, first-start wait and expiry\n";
}
