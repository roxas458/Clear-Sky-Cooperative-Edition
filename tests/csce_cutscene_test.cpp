#include "../src/csce_cutscene.hpp"
#include <cassert>
#include <iostream>
using namespace csce_cutscene;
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
    Pose pose;pose.map="marsh";pose.v={1,2,3,0,0,1,0,1,0,75};
    assert(pose.valid());
    const Sample visual{4,key,true,pose};
    assert(visual.valid());
    assert(decode(encode({2,visual}),view)&&view.scene.pose.valid()&&view.scene.pose.v==pose.v);
    assert(may_follow(true,true,false,view,"marsh",std::chrono::milliseconds(0)));
    assert(!may_follow(false,true,false,view,"marsh",std::chrono::milliseconds(0)));
    assert(!may_follow(true,false,false,view,"marsh",std::chrono::milliseconds(0)));
    assert(!may_follow(true,true,true,view,"marsh",std::chrono::milliseconds(0)));
    assert(!may_follow(true,true,false,view,"garbage",std::chrono::milliseconds(0)));
    assert(!may_follow(true,true,false,view,"marsh",playback_lease));
    assert(!may_follow(true,true,false,view,"marsh",std::chrono::milliseconds(-1)));
    assert(state.update(2,2,visual,now));
    assert(state.read(2,now).scene.pose.valid());
    assert(state.read(2,now+playback_lease).scene.active&&!state.read(2,now+playback_lease).scene.pose.valid());
    Pose bad=pose;bad.v[0]=std::numeric_limits<float>::infinity();assert(!bad.valid());
    bad=pose;bad.v[9]=200;assert(!bad.valid());
    bad=pose;bad.v[6]=0;bad.v[7]=0;bad.v[8]=1;assert(!bad.valid());
    bad=pose;bad.map="../marsh";assert(!bad.valid());
    assert(!decode("CUT1 2 4 1 1 P1 marsh 1 2 3 0 0 1 0 1 0 nan",view));
    assert(!decode("CUT1 2 4 0 0 P1 marsh 1 2 3 0 0 1 0 1 0 75",view));
    std::cout<<"PASS cutscene ownership, transitions, playback gating and validation\n";
}
