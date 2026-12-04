#pragma once
#include "cst_story.hpp"
namespace cst_quest_execution {
// Main-thread guest-only gate. It cannot grant tasks, issue callbacks,
// change flags, or finish objectives. The native manager still evaluates
// local prerequisites and performs its normal transition exactly once.
class Gate {
    bool enabled_=false;
    unsigned host_=0;
    uint64_t revision_=0;
    cst_story::Journal journal_;
    cst_story::Clock::time_point at_{};
public:
    void clear(){host_=0;revision_=0;journal_={};at_={};}
    void enable(bool value){enabled_=value;clear();}
    bool enabled()const{return enabled_;}
    void publish(const cst_story::Snapshot& snapshot,const std::string& map,
                 cst_story::Clock::time_point now=cst_story::Clock::now()){
        if(!enabled_)return;
        const auto h=snapshot.members.find(snapshot.host);
        if(!snapshot.host||!snapshot.revision||h==snapshot.members.end()||
           h->second.journal.map!=map||!h->second.journal.complete||
           !cst_story::valid(h->second.journal)){clear();return;}
        if(host_==snapshot.host&&(snapshot.revision<revision_||now<at_)){clear();return;}
        host_=snapshot.host;revision_=snapshot.revision;journal_=h->second.journal;at_=now;
    }
    bool permits(const std::string& map,const std::string& id,unsigned type,
                 unsigned size,unsigned index,
                 cst_story::Clock::time_point now=cst_story::Clock::now())const{
        // Fail open outside a fresh comparable scope, so a disconnect or
        // unsupported quest cannot permanently block the native game.
        if(!enabled_||!host_||now<at_||now-at_>std::chrono::seconds(2)||
           journal_.map!=map||type!=0||!index||index>=size)return true;
        const auto h=journal_.tasks.find(id);
        if(h==journal_.tasks.end()||h->second.type!=type||
           h->second.goals.size()!=size||h->second.goals.find('x')!=std::string::npos)return true;
        // Only delay a locally justified completion while host still
        // reports the objective in progress. Divergent failed states need
        // checkpoint recovery, not a forced transition or a permanent lock.
        return h->second.goals[index]!='1';
    }
};
inline Gate gate;
}
