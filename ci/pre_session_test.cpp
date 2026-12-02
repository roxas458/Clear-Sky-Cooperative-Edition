#include "../src/cst_pre_session.hpp"
#include <cassert>
#include <iostream>
using namespace cst_pre;
int main(){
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
    r.leave(h);assert(decode(r.request(g,"PREREAD",now),v)&&v.released&&v.host==0);
    assert(decode(cmd(g,"PREENTER"),v)&&v.member(g)->entered);
    r.leave(g);unsigned fresh=0;assert(decode(r.join(fresh,"Host",now),v)&&!v.released);
    assert(decode(r.request(fresh,"PREREADY "+std::to_string(v.revision)+" 1",now),v));
    assert(decode(r.request(fresh,"PRESTART "+std::to_string(v.revision),now),v)&&v.released);
    assert(decode(r.request(fresh,"PREREAD",now+std::chrono::seconds(61)),v)&&!v.released);
    assert(decode(r.request(fresh,"PREREADY "+std::to_string(v.revision)+" 1",now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PRESTART "+std::to_string(v.revision),now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PREENTER "+std::to_string(v.revision),now+std::chrono::seconds(62)),v));
    assert(decode(r.request(fresh,"PREABORT",now+std::chrono::seconds(62)),v)&&!v.released&&!v.member(fresh)->entered);
    assert(!decode("PRELOBBY 1 1 1 1 0 4 1 1 Host 0 1",v));
    std::cout<<"PASS pre-session admission, revision, transfer cohort and expiry\n";
}
