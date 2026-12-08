#include "../src/csce_native_ui.hpp"
#include <iostream>
using namespace csce_native_ui;
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";return 1;} } while(0)
int main(){
    Panel p;Action a;Context off{},on{true,true,true,2,1};
    CHECK(!p.key(Key::Enter,off,a)&&a==Action::None);
    CHECK(p.key(Key::Toggle,off,a)&&p.open&&p.page==Page::Session);
    CHECK(p.key(Key::Previous,off,a)&&p.page==Page::Display);
    CHECK(p.key(Key::Enter,off,a)&&p.hud==Hud::Full);
    p.key(Key::Enter,off,a);CHECK(p.hud==Hud::Hidden);
    p.key(Key::Enter,off,a);CHECK(p.hud==Hud::Compact);
    p.key(Key::Next,on,a);p.key(Key::Next,on,a);p.key(Key::Next,on,a);
    CHECK(p.page==Page::Campaign);
    p.key(Key::Previous,on,a);CHECK(p.page==Page::Team);
    p.key(Key::Enter,on,a);CHECK(p.signal==1);
    p.key(Key::Ready,on,a);CHECK(a==Action::TeamSignal);
    p.key(Key::Ready,off,a);CHECK(a==Action::None);
    p.key(Key::Next,on,a);CHECK(p.page==Page::Campaign);
    p.key(Key::Ready,off,a);CHECK(a==Action::None);
    p.key(Key::Ready,on,a);CHECK(a==Action::Ready);
    p.key(Key::Unready,on,a);CHECK(a==Action::Unready);
    p.key(Key::CampaignGuard,on,a);CHECK(a==Action::None);
    Context owner{true,true,true,1,1};
    p.key(Key::CampaignGuard,owner,a);CHECK(a==Action::CampaignGuard);
    p.key(Key::CampaignGuard,off,a);CHECK(a==Action::None);
    p.key(Key::Next,on,a);CHECK(p.page==Page::Checkpoint);
    p.key(Key::Enter,off,a);CHECK(!p.confirm&&a==Action::None);
    p.key(Key::Enter,on,a);CHECK(p.confirm&&a==Action::None);
    p.key(Key::Back,on,a);CHECK(p.open&&!p.confirm);
    p.key(Key::Enter,on,a);p.key(Key::Enter,on,a);CHECK(!p.confirm&&a==Action::Fetch);
    p.key(Key::Enter,on,a);p.reconcile(off);CHECK(!p.confirm);
    p.key(Key::Enter,on,a);Context new_host{true,true,true,2,3};
    p.key(Key::Enter,new_host,a);CHECK(a==Action::None&&p.confirm);
    p.key(Key::Next,new_host,a);CHECK(!p.confirm&&p.page==Page::Network);
    p.key(Key::Back,on,a);CHECK(!p.open);
    // A reconnect may reuse numeric player and host IDs. Its epoch must
    // invalidate a confirmation even if the UI never drew the offline frame.
    p.key(Key::Toggle,on,a);
    for(int i=0;i<3;++i)p.key(Key::Next,on,a);
    CHECK(p.page==Page::Checkpoint);
    on.epoch=42;
    p.key(Key::Enter,on,a);CHECK(p.confirm);
    auto rejoined=on;rejoined.epoch=43;
    p.key(Key::Enter,rejoined,a);CHECK(a==Action::None&&p.confirm);
    p.key(Key::Enter,rejoined,a);CHECK(a==Action::Fetch&&!p.confirm);
    KeyLatch latch;int calls=0;
    auto handle=[&](int k){++calls;return k==4;};
    CHECK(latch.press(4,handle)&&calls==1);
    CHECK(latch.press(4,handle)&&calls==1);
    CHECK(latch.held(4)&&latch.release(4)&&!latch.held(4));
    CHECK(latch.press(4,handle)&&calls==2);
    CHECK(!latch.press(2,handle)&&calls==3&&!latch.release(2));
    latch.reset();CHECK(!latch.held(4));
    CHECK(safe_text("a\nb")=="a?b");
    CHECK(tokens("NET cache=on hits=2").size()==3);
    std::cout<<"PASS native menu state, role gates, confirmation, navigation, display\n";
}
