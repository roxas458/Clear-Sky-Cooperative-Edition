#include "../src/csce_shared_start.hpp"
#include <cassert>
#include <iostream>

using namespace csce_shared_start;
int main(){
    const std::string empty="BOOT1 recovery 0 0 0";
    assert(first_checkpoint_host("lan_host",empty,true));
    assert(!first_checkpoint_host("lan_guest",empty,true));
    assert(!first_checkpoint_host("lan_host",empty,false));
    assert(!first_checkpoint_host("lan_host","",true));
    assert(!first_checkpoint_host("lan_host","BOOT1 recovery 1 32 123",true));
    FirstSave save;
    const auto now=Clock::now();
    assert(!save.arm(false,"start",now));
    assert(!save.arm(true,"",now));
    assert(!save.arm(true,"../start",now));
    assert(!save.written("start",now));
    assert(save.arm(true,"start",now));
    assert(!save.written("autosave",now));
    assert(!save.written("start",now+save_intent_limit));
    assert(save.arm(true,"start",now));
    assert(save.written("start",now+std::chrono::seconds(1)));
    assert(!save.written("start",now+std::chrono::seconds(2)));
    // A failed bridge queue allows another deliberate save; accepted work does not.
    assert(save.arm(true,"second",now));
    assert(save.written("second",now));
    save.queued();
    assert(save.done()&&!save.arm(true,"third",now));
    assert(!save.written("third",now));
    std::cout<<"PASS first-save intent, exact filename, expiry and one-shot queue\n";
}
