#include "../src/csce_dialogue.hpp"
#include <cassert>
#include <iostream>
using namespace csce_dialogue;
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
    assert(c.choose("topic","3"));
    assert(c.line(1,"topic","reply"));
    assert(c.sample().choice_dialog=="topic"&&c.sample().choice=="3");
    assert(decode(encode({1,c.sample()}),v)&&v.talk.choice=="3");
    assert(!c.choose("topic","bad choice"));
    assert(state.update(1,1,c.sample(),now));
    assert(!state.update(1,1,greeting,now));
    auto conflict=c.sample();conflict.phrase="different";
    assert(!state.update(1,1,conflict,now));
    assert(!c.line(1,"topic","a b"));
    c.close();const auto closed=c.sample();
    assert(closed.choice=="-"&&closed.choice_dialog=="-");
    c.close();assert(c.sample().revision==closed.revision);
    assert(state.update(1,1,closed,now));
    assert(!state.read(1,"marsh",now).talk.active);
    assert(!state.read(2,"marsh",now).host);
    assert(!state.update(1,1,greeting,now));
    for(auto line:{"DIALOG1 0 1 1 3 2 marsh topic reply - -",
        "DIALOG1 1 3 1 65536 2 marsh topic reply - -",
        "DIALOG1 1 3 1 3 3 marsh topic reply - -",
        "DIALOG1 1 3 0 3 2 marsh topic reply - -",
        "DIALOG1 1 3 1 3 2 ../map topic reply - -",
        "DIALOG1 1 3 1 3 2 marsh topic reply - - extra",
        "DIALOG1 1 3 1 3 2 marsh topic reply topic -"})
        assert(!decode(line,v));
    GuestHold hold;Sample request;
    request.active=true;request.revision=1;request.map="marsh";request.npc=42;
    request.target_name="marsh_stalker_42";request.target_section="stalker";
    assert(decode(encode({1,request}),v)&&v.talk.target_name==request.target_name);
    assert(!state.update(1,1,request,now));
    assert(!hold.update(1,1,request,now));
    assert(hold.update(2,1,request,now));
    assert(!hold.update(3,1,request,now));
    assert(hold.read(1,"marsh",now).talk.npc==42);
    assert(!hold.read(1,"other",now).host);
    assert(!hold.read(3,"marsh",now).host);
    assert(!hold.read(1,"marsh",now+lease).host);
    auto wrong_request=request;wrong_request.target_section="other";
    assert(!hold.update(2,1,wrong_request,now));
    auto scripted=request;scripted.speaker=2;scripted.phrase="reply";
    assert(!hold.update(2,1,scripted,now));
    Sample release;release.revision=2;
    assert(hold.update(2,1,release,now)&&!hold.read(1,"marsh",now).host);
    assert(!hold.update(2,1,request,now));
    assert(hold.update(3,1,request,now));
    ChoiceFeed feed;Choice first{1,"marsh","st_dialogue_choice"};
    auto live=[](unsigned id,const std::string& map){return id>=1&&id<=3&&map=="marsh";};
    assert(!feed.exchange(1,"marsh",first,live,now).sender);
    auto got=feed.exchange(2,"marsh",{},live,now);
    assert(got.sender==1&&got.choice.text==first.text);
    ChoiceView visible;assert(choice_decode(choice_encode(got),visible)&&visible.sender==1);
    assert(!feed.exchange(3,"other",{},live,now).sender);
    assert(!feed.exchange(1,"marsh",first,live,now+choice_lease).sender);
    assert(!feed.exchange(2,"marsh",{},live,now+choice_lease).sender);
    Choice second{1,"marsh","guest_reply"};
    feed.exchange(2,"marsh",second,live,now+choice_lease);
    assert(feed.exchange(1,"marsh",{},live,now+choice_lease).sender==2);
    assert(!choice_decode("DIALOGCHOICE1 1 1 marsh bad key",visible));
    feed.scope(1);feed.exchange(1,"marsh",first,live,now);
    assert(feed.exchange(2,"marsh",{},live,now).sender==1);
    feed.scope(2);assert(!feed.exchange(2,"marsh",{},live,now).sender);
    // Localized captions and legacy string table keys round-trip independently.
    assert(choice_text_encode("st_dialogue_choice")=="st_dialogue_choice");
    auto literal=choice_text_encode("Hello, stalker!");
    assert(!literal.empty()&&literal.front()=='~');
    std::string decoded;
    assert(choice_literal_decode(literal,decoded)&&decoded=="Hello, stalker!");
    const std::string localized="\xd0\x94\xd0\xb0";
    assert(choice_literal_decode(choice_text_encode(localized),decoded)&&decoded==localized);
    assert(choice_text_encode("bad\ncaption").empty());
    assert(choice_text_encode(std::string(literal_limit+1,'x')).empty());
    assert(!choice_literal_decode("~00",decoded)&&!choice_literal_decode("~zz",decoded));
    Choice caption{3,"marsh",literal};
    assert(caption.valid()&&choice_decode(choice_encode({1,caption}),visible)&&visible.choice.text==literal);
    Choice largest{4,std::string(64,'m'),choice_text_encode(std::string(literal_limit,'a'))};
    assert(largest.valid()&&choice_encode({1,largest}).size()<=wire_limit);
    // Expired and previous-map notifications cannot be resurrected.
    ChoiceFeed stable;stable.scope(1);
    std::string host_map="marsh";
    auto scoped=[&](unsigned id,const std::string& map){return id==1?map==host_map:id==2&&map=="marsh";};
    stable.exchange(1,"marsh",first,scoped,now);
    assert(stable.exchange(2,"marsh",{},scoped,now).sender==1);
    host_map="garbage";
    assert(!stable.exchange(2,"marsh",{},scoped,now).sender);
    host_map="marsh";
    stable.exchange(1,"marsh",first,scoped,now);
    assert(!stable.exchange(2,"marsh",{},scoped,now).sender);
    Choice next{2,"marsh","next_choice"};
    stable.exchange(1,"marsh",next,scoped,now);
    assert(stable.exchange(2,"marsh",{},scoped,now).choice.serial==2);
    stable.exchange(1,"marsh",next,scoped,now+choice_lease);
    assert(!stable.exchange(2,"marsh",{},scoped,now+choice_lease).sender);
    stable.prune([](unsigned id){return id!=1;});
    stable.exchange(1,"marsh",first,scoped,now+choice_lease);
    assert(stable.exchange(2,"marsh",{},scoped,now+choice_lease).sender==1);
    std::cout<<"PASS dialogue snapshot, host ownership, map, revision, expiry and choice feed\n";
}
