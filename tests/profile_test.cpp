#include "../engine/csce_actor_profile.hpp"
#include <iostream>
#include <vector>
#define CHECK(x) do { if(!(x)) { std::cerr<<#x<<" at "<<__LINE__<<'\n'; return 1; } } while(0)
int main() {
    using namespace csce_profile;
    CHECK(safe_asset("actors\\test.ogf",true));
    CHECK(!safe_asset("../test.ogf",true)); CHECK(!safe_asset("C:/test.ogf",true));
    CHECK(!safe_asset("actors/test",true)); CHECK(!safe_asset("idle;test",false));
    Profile p; p.cycles[0]="idle"; p.cycles[1]="walk"; p.cycles[2]="missing";
    AnimationState state; std::vector<std::string> calls;
    auto play=[&](const std::string& s){calls.push_back(s);return s!="missing";};
    CHECK(state.update(1,p,play)); CHECK(!state.update(1,p,play)); CHECK(calls.size()==1);
    CHECK(state.update(2,p,play)); CHECK(calls.size()==3 && calls.back()=="idle");
    CHECK(state.update(3,p,play)); CHECK(calls.size()==4); CHECK(!state.update(9,p,play));
    ScreenPoint pt; CHECK(project(1,-1,1,2,pt)); CHECK(pt.x==.5f&&pt.y==.5f);
    CHECK(!project(0,0,1,-1,pt)); CHECK(!project(3,0,1,2,pt)); CHECK(!project(0,0,3,2,pt));
    std::cout<<"PASS: profile validation, motion transition, fallback, projection\n";
}
