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
    std::cout<<"PASS pre-session admission, revision, prepare/commit, lease and expiry\n";
}
