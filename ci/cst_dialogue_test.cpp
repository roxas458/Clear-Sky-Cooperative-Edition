#include "../src/cst_dialogue.hpp"
#include <cassert>
#include <iostream>
using namespace cst_dialogue;
int main(){
    Capture c;State state;View v;const auto now=Clock::now();
    assert(!c.line(1,"topic","answer"));
    assert(!c.begin("../map",3));
    assert(c.begin("marsh",3));
    assert(c.line(2,"topic","greeting"));
    auto greeting=c.sample();
    assert(!state.update(2,1,greeting,now));
    assert(state.update(1,1,greeting,now));
    assert(state.update(1,1,greeting,now));
    assert(decode(encode(state.read(1,"marsh",now)),v));
    assert(v.host==1&&v.talk.speaker==2&&v.talk.phrase=="greeting");
    assert(!state.read(1,"other",now).host);
    assert(!state.read(1,"marsh",now+lease).host);
    assert(c.line(1,"topic","reply"));
    assert(state.update(1,1,c.sample(),now));
    assert(!state.update(1,1,greeting,now));
    auto conflict=c.sample();conflict.phrase="different";
    assert(!state.update(1,1,conflict,now));
    assert(!c.line(1,"topic","a b"));
    c.close();const auto closed=c.sample();
    c.close();assert(c.sample().revision==closed.revision);
    assert(state.update(1,1,closed,now));
    assert(!state.read(1,"marsh",now).talk.active);
    assert(!state.read(2,"marsh",now).host);
    assert(!state.update(1,1,greeting,now));
    for(auto line:{"DIALOG1 0 1 1 3 2 marsh topic reply",
        "DIALOG1 1 3 1 65536 2 marsh topic reply",
        "DIALOG1 1 3 1 3 3 marsh topic reply",
        "DIALOG1 1 3 0 3 2 marsh topic reply",
        "DIALOG1 1 3 1 3 2 ../map topic reply",
        "DIALOG1 1 3 1 3 2 marsh topic reply extra"})
        assert(!decode(line,v));
    std::cout<<"PASS dialogue snapshot, host ownership, map, revision and expiry\n";
}
