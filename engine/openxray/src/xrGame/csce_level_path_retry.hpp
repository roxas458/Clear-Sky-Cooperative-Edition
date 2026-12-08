#pragma once
#include <cstdint>

// A delayed retry is not a queued job. Only the device queue can put the
// movement manager into the state that waits for a completion callback.
class CstLevelPathRetry {
    std::uint32_t failed_at_=0;
    bool delayed_=false;

public:
    void failed(std::uint32_t now){ failed_at_=now;delayed_=true; }
    void clear(){ delayed_=false; }
    template<class Submit>
    void enqueue(std::uint32_t now,std::uint32_t delay,bool& pending,Submit submit){
        if(pending||(delayed_&&now-failed_at_<delay))return;
        submit();
        pending=true;
        clear();
    }
};
