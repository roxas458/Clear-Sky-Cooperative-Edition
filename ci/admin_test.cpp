#include "../src/cst_admin.hpp"
#include <cassert>
#include <iostream>
using namespace cst_admin;
int main(){
    std::string a(64,'a'),b(64,'b');
    Accounts accounts;
    std::istringstream input("CSTACCESS1 2 Host admin "+a+" Guest player "+b);
    assert(parse(input,accounts));
    std::istringstream duplicate("CSTACCESS1 2 Host admin "+a+" Guest player "+a);
    Accounts invalid;assert(!parse(duplicate,invalid));
    Gate gate;assert(gate.permits("","Guest"));gate.configure(accounts);
    assert(!gate.permits("","Host")&&!gate.auth("Guest",a));
    assert(gate.auth("Host",a)&&gate.auth("Guest",b));
    assert(!gate.permits("Guest","Host")&&gate.permits("Guest","Guest"));
    gate.enter(1,"Host");gate.enter(2,"Guest");
    auto cmd=[&](unsigned id,const char* s){std::istringstream in(s);return gate.command(id,"",in);};
    std::istringstream anon("EVENTS"), admin("EVENTS");
    assert(gate.command(0,"",anon)=="ERR admin_denied");
    assert(gate.command(0,"Host",admin).rfind("ADMINEVENTS 1 ",0)==0);
    assert(cmd(2,"ROLE")=="ADMINROLE player");
    assert(cmd(2,"KICK Host")=="ERR admin_denied");
    assert(cmd(1,"BLOCK Guest")=="OK ADMIN BLOCK"&&gate.denied(2));
    assert(!gate.auth("Guest",b)&&!gate.permits("Guest","Guest"));
    assert(cmd(1,"UNBLOCK Guest")=="OK ADMIN UNBLOCK");
    assert(gate.denied(2));gate.leave(2);
    assert(gate.auth("Guest",b));gate.enter(3,"Guest");
    assert(cmd(1,"KICK Guest")=="OK ADMIN KICK"&&gate.denied(3));
    auto log=cmd(1,"EVENTS");assert(log.find("block Guest")!=std::string::npos&&log.find(b)==std::string::npos);
    SocketSlots slots;
    for(unsigned i=0;i<socket_limit;++i)assert(slots.acquire());
    assert(!slots.acquire());slots.release();assert(slots.acquire());
    for(unsigned i=0;i<socket_limit;++i)slots.release();
    std::cout<<"PASS private access policy, roles, revocation and handler limit\n";
}
