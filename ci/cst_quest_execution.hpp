#pragma once
#include "cst_story.hpp"
namespace cst_quest_execution {
// Guest-only. The ordinary task manager remains the only mutation path.
// No root completion, forced task creation, flag writes or Lua dispatch
// from the network thread. The caller checks the local objective definition.
class Gate {
    bool enabled_=false;
    unsigned host_=0;
    uint64_t revision_=0,sample_=0;
    cst_story::Journal journal_,previous_;
    cst_story::Clock::time_point at_{},sampled_{};
public:
    explicit Gate(bool enabled=false):enabled_(enabled){}
    void clear(){host_=0;revision_=sample_=0;journal_={};previous_={};at_=sampled_={};}
    void enable(bool value){enabled_=value;clear();}
    bool enabled()const{return enabled_;}
    void publish(const cst_story::Snapshot& snapshot,const std::string& map,
                 cst_story::Clock::time_point now=cst_story::Clock::now(),uint64_t sample=0){
        if(!enabled_)return;
        const auto h=snapshot.members.find(snapshot.host);
        if(!snapshot.host||!snapshot.revision||h==snapshot.members.end()||
           h->second.journal.map!=map||!h->second.journal.complete||
           !cst_story::valid(h->second.journal)){clear();return;}
        if(host_!=snapshot.host||journal_.map!=map)clear();
        if(host_&&(snapshot.revision<revision_||now<at_||(sample&&sample<sample_))){clear();return;}
        // A receive serial identifies an immutable bridge reply. Never
        // let a reused serial change the evidence or extend its lifetime.
        if(sample&&sample==sample_){
            if(snapshot.revision!=revision_||!(h->second.journal==journal_)){clear();return;}
            return;
        }
        if(sample&&sample!=sample_){
            previous_=(sample_&&now>=sampled_&&now-sampled_<=std::chrono::seconds(2))?journal_:cst_story::Journal{};
            sample_=sample;sampled_=now;
        }else if(!sample){previous_={};sample_=0;sampled_={};}
        host_=snapshot.host;revision_=snapshot.revision;journal_=h->second.journal;at_=now;
    }
    bool permits(const std::string& map,const std::string& id,unsigned type,
                 unsigned size,unsigned index,
                 cst_story::Clock::time_point now=cst_story::Clock::now())const{
        // Fail open if a local completion is independently justified and
        // the comparable host view is unavailable. Never block story forever.
        if(!enabled_||!host_||now<at_||now-at_>std::chrono::seconds(2)||
           journal_.map!=map||type!=0||!index||index>=size)return true;
        const auto h=journal_.tasks.find(id);
        if(h==journal_.tasks.end()||h->second.type!=type||
           h->second.goals.size()!=size||h->second.goals.find('x')!=std::string::npos)return true;
        return h->second.goals[index]!='1';
    }
    // Two independently received server replies must agree. A repeated
    // render/frame read of the same bridge cache cannot create a grant.
    bool completed(const std::string& map,const std::string& id,unsigned type,
        unsigned size,unsigned index,const std::vector<std::string>& required,
        cst_story::Clock::time_point now=cst_story::Clock::now())const{
        if(!enabled_||!host_||!sample_||now<sampled_||
           now-sampled_>std::chrono::milliseconds(1800)||type!=0||
           !index||index>=size||required.empty()||required.size()>128||
           journal_.map!=map||previous_.map!=map)return false;
        const auto agrees=[&](const cst_story::Journal& j){
            if(!j.complete||!j.flags_observed||!j.flags_complete)return false;
            const auto h=j.tasks.find(id);
            if(h==j.tasks.end()||h->second.type!=type||h->second.goals.size()!=size||
               h->second.goals.find('x')!=std::string::npos||
               h->second.goals[0]=='0'||h->second.goals[index]!='2')return false;
            for(const auto& flag:required)
                if(flag=="-"||!cst_story::token(flag)||!j.flags.count(flag))return false;
            return true;
        };
        return agrees(previous_)&&agrees(journal_);
    }
};
// Default only the global guest coordination instance to enabled; all
// grants are cleared in host/singleplayer/reset paths.
inline Gate gate{true};
}
