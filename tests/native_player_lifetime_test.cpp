#include "../engine/csce_native_player_lifetime.hpp"
#include "../engine/csce_peer_contacts.hpp"
#include <cassert>
#include <iostream>
#include <limits>
using namespace csce_native_player;
int main(){
    Registry r;
    Peer a{2,11,1},b{3,12,1};
    assert(r.update("marsh",{a,b}));
    assert(r.contains(a)&&r.contains(b)&&r.native_count()==0&&r.desired_count()==2);
    assert(!r.attach(a,{1,123,1},1)); // local story actor
    assert(!r.attach(a,{no_object,123,1},1));
    assert(!r.attach(a,{4,0,1},1));
    assert(r.attach(a,{4,123,1},1));
    assert(!r.attach(b,{4,456,2},1));
    assert(!r.attach(b,{5,123,2},1));
    assert(r.attach(b,{5,456,2},1));
    assert(r.update("marsh",{a,b})&&r.native_count()==2);
    auto next=a;next.binding=13;next.incarnation=2;
    assert(r.update("marsh",{next,b}));
    assert(!r.contains(a)&&r.contains(next)&&r.native_count()==1);
    assert(!r.attach(next,{4,789,3},1)); // old ID not yet retired
    auto retired=r.take_retired();
    assert(retired.size()==1&&retired[0].id==4&&retired[0].instance==123&&retired[0].ticket==1);
    assert(r.attach(next,{6,789,3},1));
    assert(r.update("cordon",{next}));
    retired=r.take_retired();
    assert(retired.size()==2&&r.native_count()==0);
    auto duplicate=next;duplicate.connection=3;
    assert(!r.update("cordon",{next,duplicate}));
    assert(!r.contains(next));
    assert(r.update("cordon",{next}));
    assert(r.attach(next,{6,987,4},1));
    const auto current=r.handle(next);
    assert(current.id==6&&current.instance==987&&current.ticket==4);
    assert(r.handle(a).id==no_object);
    assert(!r.detach(a,current)); // stale peer identity
    assert(!r.detach(next,{6,789,3})); // stale instance at same ID
    assert(!r.detach(next,{6,987,3})); // same ID/address, old reservation
    assert(r.detach(next,current));
    assert(r.handle(next).id==no_object&&r.native_count()==0);
    assert(!r.attach(next,{6,321,5},1)); // wait for retirement
    retired=r.take_retired();
    assert(retired.size()==1&&retired[0].instance==987);
    assert(r.attach(next,{6,987,5},1));
    assert(!r.detach(next,current)); // recycled ID and address, new ticket
    r.clear();
    assert(!r.contains(next)&&r.native_count()==0);
    retired=r.take_retired();
    assert(retired.size()==1&&retired[0].instance==987);
    Identity identity;
    assert(!identity.bind({})&&!identity.matches(a));
    assert(identity.bind(a)&&identity.matches(a));
    assert(!identity.bind(b)&&!identity.matches(b)&&!identity.matches(next));
    auto other=a;other.binding++;
    assert(!identity.matches(other));
    identity.clear();assert(!identity.matches(a));
    assert(identity.bind(next)&&identity.matches(next)&&!identity.matches(a));
    assert(r.desired_count()==0);
    MotionFilter motion;
    const auto t=MotionFilter::Clock::now();
    assert(motion.update({0,0,0,3.13f},t));
    assert(motion.update({1,.4f,0,-3.13f},t+std::chrono::milliseconds(16)));
    const auto mid=motion.current();
    assert(mid.x>0&&mid.x<1&&mid.y>mid.x*.4f&&mid.y<.4f);
    assert(std::abs(mid.yaw)>3.f); // shortest turn across +/- pi
    assert(!motion.update({2,0,0,0},t));
    assert(!motion.update({std::numeric_limits<float>::quiet_NaN(),0,0,0},t));
    assert(motion.current().x==mid.x);
    assert(motion.update({10,2,0,0},t+std::chrono::milliseconds(32)));
    assert(motion.current().x==10&&motion.current().y==2);
    assert(motion.update({10,3,0,0},t+std::chrono::milliseconds(48)));
    assert(motion.current().y==3); // vertical correction is immediate
    assert(motion.update({11,3,0,0},t+std::chrono::seconds(1)));
    assert(motion.current().x==11);
    assert(motion.update({12,3,0,0},t+std::chrono::milliseconds(1016)));
    assert(motion.current().x>11&&motion.current().x<12);
    motion.clear();
    assert(motion.update({-5,-2,7,0},t)&&motion.current().x==-5);
    motion.clear();
    assert(motion.update({0,0,0,0},t));
    assert(motion.update({1,.4f,0,0},t+std::chrono::milliseconds(16),true));
    assert(motion.current().y==.4f&&motion.current().x>0&&motion.current().x<1);
    assert(motion.update({1,.8f,0,0},t+std::chrono::milliseconds(32),false));
    assert(motion.current().y>.4f&&motion.current().y<.8f);
    assert(motion.update({1,.5f,0,0},t+std::chrono::milliseconds(48),true)&&motion.current().y==.5f);
    Fresh fresh;
    const auto at=Fresh::Clock::now();
    assert(!fresh.current(at));fresh.observe(at);
    assert(fresh.current(at)&&fresh.current(at+std::chrono::seconds(1)));
    assert(!fresh.current(at-std::chrono::milliseconds(1))&&!fresh.current(at+std::chrono::milliseconds(1001)));
    fresh.clear();assert(!fresh.current(at));
    assert(r.update("marsh",{a,b})&&r.entries().size()==2);
    assert(r.attach(a,{4,123,7},1));
    assert(r.entries().at(a.connection).handle.ticket==7);
    assert(r.update("marsh",{b})&&!r.entries().count(a.connection));
    assert(r.entries().at(b.connection).handle.id==no_object);
    Recognition recognition;
    Presence first;first.peer=a;first.handle={4,123,7};first.scope=100;
    first.transform={3,0,0,0};first.name="Guest";first.faction="stalker";
    Presence second=first;second.peer=b;second.handle={5,456,8};second.transform={1,0,0,0};
    recognition.publish(first,at);recognition.publish(second,at);
    auto verify=[](const Presence&){return true;};
    auto peers=recognition.nearby(100,{0,0,0,0},4,verify,at);
    assert(peers.size()==2&&peers[0].presence.peer.connection==b.connection&&peers[1].distance==3);
    assert(recognition.nearby(100,{0,0,0,0},2,verify,at).size()==1);
    assert(recognition.nearby(101,{0,0,0,0},4,verify,at).empty());
    assert(recognition.nearby(100,{0,0,0,0},31,verify,at).empty());
    assert(recognition.nearby(100,{0,0,0,0},4,verify,at+std::chrono::seconds(2)).empty());
    assert(recognition.nearby(100,{0,0,0,0},4,[](const Presence& p){return p.handle.ticket==7;},at).size()==1);
    recognition.remove(4,6);assert(recognition.nearby(100,{0,0,0,0},4,verify,at).size()==2);
    recognition.remove(4,7);assert(recognition.nearby(100,{0,0,0,0},4,verify,at).size()==1);
    first.scope=101;first.handle.ticket=9;recognition.publish(first,at);
    assert(recognition.nearby(100,{0,0,0,0},4,verify,at).empty());
    assert(recognition.nearby(101,{0,0,0,0},4,verify,at).size()==1);
    recognition.clear();
    assert(recognition.nearby(101,{0,0,0,0},4,verify,at).empty());
    // Value-only contact snapshots must respect scope, lifetime, native
    // verification, pose and nearest contact without engine pointers.
    first.scope=100;first.motion=0;second.scope=100;second.motion=4;
    recognition.publish(first,at);recognition.publish(second,at);
    auto contacts=recognition.contacts(100,verify,at);
    assert(contacts.size()==2&&recognition.contacts(101,verify,at).empty());
    assert(recognition.contacts(100,[](const Presence& p){return p.handle.ticket==9;},at).size()==1);
    csce_peer_contacts::Hit contact;
    assert(csce_peer_contacts::first(contacts,{-1,.5f,0},{1,0,0},5,contact,at)&&contact.peer.connection==b.connection);
    assert(csce_peer_contacts::first(contacts,{-1,1.5f,0},{1,0,0},5,contact,at)&&contact.peer.connection==a.connection);
    assert(!csce_peer_contacts::first(contacts,{-1,.5f,0},{1,0,0},.5f,contact,at));
    assert(!csce_peer_contacts::first(contacts,{-1,.5f,0},{1,0,0},5,contact,at+std::chrono::seconds(2)));
    recognition.clear();assert(recognition.contacts(100,verify,at).empty());
    RetryBook retry;
    assert(retry.allow(a,at));
    assert(!retry.allow(a,at+std::chrono::milliseconds(999)));
    assert(retry.allow(a,at+std::chrono::seconds(1)));
    assert(!retry.allow(a,at));
    assert(retry.allow(next,at)); // same connection, different generation
    assert(retry.allow(b,at));
    retry.prune({next});
    assert(retry.allow(b,at));
    assert(!retry.allow(next,at));
    assert(!retry.erase(a)); // old incarnation cannot reset new one's budget
    assert(!retry.erase({}));
    assert(!retry.allow(next,at));
    assert(retry.erase(next));
    assert(!retry.erase(next));
    assert(retry.allow(next,at)); // current visual can be replaced immediately
    assert(!retry.allow(b,at)); // unrelated peer retains its budget
    retry.clear();assert(retry.allow(next,at));
    assert(!retry.allow({},at));
    std::cout<<"PASS native player lifetime, recognition and identity-bound retry budget\n";
}
