#include "../src/cst_cutscene.hpp"
#include <cassert>
#include <iostream>
using namespace cst_cutscene;
int main(){
    State state;const auto now=Clock::now();
    const auto key=camera_key("camera\\intro.anm",15);
    assert(key&&key==camera_key("CAMERA/INTRO.ANM",15));
    assert(key!=camera_key("camera/intro.anm",16));
    assert(!state.update(2,1,{1,key,true},now));
    assert(state.update(1,1,{1,key,true},now));
    View view;
    assert(decode(encode(state.read(1,now)),view)&&view.host==1&&view.scene.active&&view.scene.key==key);
    assert(compare(view,{9,key,true})==Match::SameCamera);
    assert(compare(view,{9,key+1,true})==Match::Different);
    assert(compare(view,{9,0,false})==Match::HostOnly);
    assert(compare(View{1,{1,0,false}},{9,key,true})==Match::LocalOnly);
    assert(compare(View{1,{1,0,false}},{9,0,false})==Match::Idle);
    assert(compare(View{},{9,key,true})==Match::Waiting);
    assert(!state.update(1,1,{0,0,false},now));
    assert(!state.update(1,1,{1,key+1,true},now));
    assert(state.update(1,1,{1,0,false},now));
    assert(!state.read(1,now).scene.active);
    assert(!state.update(1,1,{1,key,true},now));
    assert(state.update(1,1,{2,key,true},now));
    assert(!state.read(2,now).host);
    assert(!state.read(1,now+lifetime).host);
    assert(state.update(2,2,{1,key,true},now));
    assert(state.read(2,now).host==2);
    for(const char* bad:{"CUT1 0 1 1 1","CUT1 1 1 2 3","CUT1 1 1 0 3",
                         "CUT1 1 -1 1 3","CUT1 1 1 1 0","CUT1 1 1 1 3 extra"})
        assert(!decode(bad,view));
    std::cout<<"PASS cutscene ownership, transitions, stale expiry and validation\n";
}
