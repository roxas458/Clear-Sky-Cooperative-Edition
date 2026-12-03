#pragma once
#include <chrono>
#include <string>

namespace cst_shared_start {
using Clock=std::chrono::steady_clock;
constexpr auto waiting_limit=std::chrono::minutes(10);
constexpr auto save_intent_limit=std::chrono::seconds(15);
inline bool named_save(const std::string& value){
    return !value.empty()&&value.size()<=64&&value.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")==std::string::npos;
}
// A named manual save request is not a successful write. Match the native
// storage callback, including the exact filename, before asking the bridge.
class FirstSave {
    std::string intent_;
    Clock::time_point deadline_{};
    bool queued_=false;
public:
    bool arm(bool fresh_host,const std::string& name,Clock::time_point now=Clock::now()){
        if(!fresh_host||queued_||!named_save(name))return false;
        intent_=name;deadline_=now+save_intent_limit;return true;
    }
    bool written(const std::string& name,Clock::time_point now=Clock::now()){
        if(queued_||intent_.empty()||now>=deadline_||intent_!=name)return false;
        intent_.clear();return true;
    }
    void queued(){queued_=true;intent_.clear();}
    bool done()const{return queued_;}
};
}
