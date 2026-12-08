#pragma once
#include "csce_story.hpp"
namespace csce_quest_execution {
// Native story and additional tasks share the same conservative proof.
inline bool supported_type(unsigned type){return type==0||type==1;}
// Guest-only. The ordinary task manager remains the only mutation path.
// No forced task creation, flag writes or Lua dispatch
// from the network thread. The caller checks the local objective definition.
class Gate {
    bool enabled_=false;
    unsigned host_=0;
    uint64_t revision_=0,sample_=0;
    csce_story::Journal journal_,previous_;
    csce_story::Clock::time_point at_{},sampled_{},previous_at_{};
    mutable std::map<std::pair<std::string,unsigned>,csce_story::Clock::time_point> pending_;
    bool delay(const std::string& id,unsigned index,csce_story::Clock::time_point now)const{
        const auto key=std::make_pair(id,index);
        auto it=pending_.find(key);
        if(it==pending_.end()){
            // Bound by the maximum objectives in a complete journal.
            // Saturation must allow native completion, not block it.
            if(pending_.size()>=csce_story::objective_limit)return false;
            it=pending_.emplace(key,now).first;
        }
        return now>=it->second&&now-it->second<std::chrono::seconds(5);
    }
public:
    explicit Gate(bool enabled=false):enabled_(enabled){}
    void clear(){host_=0;revision_=sample_=0;journal_={};previous_={};at_=sampled_=previous_at_={};pending_.clear();}
    void enable(bool value){enabled_=value;clear();}
    bool enabled()const{return enabled_;}
    const char* evidence(csce_story::Clock::time_point now)const{
        if(!enabled_)return "disabled";
        if(!host_||!sample_)return "no_fresh_host";
        if(now<sampled_||now-sampled_>std::chrono::milliseconds(1800))return "expired";
        if(!journal_.flags_observed)return "flags_unobserved";
        if(!previous_.complete||now<previous_at_||now-previous_at_>std::chrono::seconds(2))return "await_second_sample";
        if(!previous_.flags_observed)return "previous_flags_unobserved";
        if(!journal_.flags_complete||!previous_.flags_complete)return "two_fresh_partial_flags";
        return "two_fresh_journals";
    }
    void publish(const csce_story::Snapshot& snapshot,const std::string& map,
                 csce_story::Clock::time_point now=csce_story::Clock::now(),uint64_t sample=0){
        if(!enabled_)return;
        const auto h=snapshot.members.find(snapshot.host);
        if(!snapshot.host||!snapshot.revision||h==snapshot.members.end()||
           h->second.journal.map!=map||!h->second.journal.complete||
           !csce_story::valid(h->second.journal)){clear();return;}
        if(host_!=snapshot.host||journal_.map!=map)clear();
        if(host_&&(snapshot.revision<revision_||now<at_||(sample&&sample<sample_))){clear();return;}
        // A receive serial identifies an immutable bridge reply. Never
        // let a reused serial change the evidence or extend its lifetime.
        if(sample&&sample==sample_){
            if(snapshot.revision!=revision_||!(h->second.journal==journal_)){clear();return;}
            return;
        }
        if(sample&&sample!=sample_){
            const bool continuous=sample_&&now>=sampled_&&now-sampled_<=std::chrono::seconds(2);
            previous_=continuous?journal_:csce_story::Journal{};
            previous_at_=continuous?sampled_:csce_story::Clock::time_point{};
            sample_=sample;sampled_=now;
        }else if(!sample){previous_={};sample_=0;sampled_=previous_at_={};}
        host_=snapshot.host;revision_=snapshot.revision;journal_=h->second.journal;at_=now;
    }
    // Runtime proof is keyed by a host upload, not by the guest receive serial.
    // The server supplies a bounded age; repeated views never renew evidence.
    void publish_host(const csce_story::Snapshot& snapshot,const std::string& map,
                      csce_story::Clock::time_point now=csce_story::Clock::now()){
        if(!enabled_)return;
        const auto h=snapshot.members.find(snapshot.host);
        if(!snapshot.host_observation||snapshot.host_age_ms>1500||
           h==snapshot.members.end()||h->second.journal.map!=map||
           !h->second.journal.complete||!csce_story::valid(h->second.journal)){
            clear();return;
        }
        if(host_==snapshot.host&&journal_.map==map&&sample_){
            if(snapshot.host_observation<sample_||snapshot.revision<revision_)return;
            if(snapshot.host_observation==sample_){
                if(!(h->second.journal==journal_)){clear();return;}
                revision_=snapshot.revision;
                return;
            }
        }
        const auto observed=now-std::chrono::milliseconds(snapshot.host_age_ms);
        publish(snapshot,map,observed,snapshot.host_observation);
    }
    // The fallback cache is allowed only to retain identical evidence;
    // it cannot refresh either timestamp or establish a second proof.
    void retain_cached(const csce_story::Snapshot& snapshot,const std::string& map){
        const auto h=snapshot.members.find(snapshot.host);
        if(!host_||snapshot.host!=host_||snapshot.revision!=revision_||h==snapshot.members.end()||
           journal_.map!=map||!(h->second.journal==journal_))clear();
    }
    bool permits(const std::string& map,const std::string& id,unsigned type,
                 unsigned size,unsigned index,
                 csce_story::Clock::time_point now=csce_story::Clock::now())const{
        // Fail open if a local completion is independently justified and
        // the comparable host view is unavailable. Never block story forever.
        if(!enabled_||!host_||now<at_||now-at_>std::chrono::seconds(2)||
           journal_.map!=map||!supported_type(type)||!index||index>=size)return true;
        const auto h=journal_.tasks.find(id);
        if(h==journal_.tasks.end()||h->second.type!=type||
           h->second.goals.size()!=size||h->second.goals.find('x')!=std::string::npos)return true;
        return h->second.goals[index]!='1'||!delay(id,index,now);
    }
    // A root task is terminal only after all local children completed
    // independently or through their own confirmed grants. Never cascade
    // a host root state into unfinished or failed local objectives.
    static bool root_ready(const std::string& local){
        return csce_story::states(local)&&local.front()=='1'&&
            local.find_first_not_of("2",1)==std::string::npos;
    }
    bool root_permits(const std::string& map,const std::string& id,unsigned type,
        const std::string& local,csce_story::Clock::time_point now=csce_story::Clock::now())const{
        if(!root_ready(local)||!enabled_||!host_||!sample_||now<sampled_||
           now-sampled_>std::chrono::milliseconds(1800)||journal_.map!=map||!supported_type(type))return true;
        const auto h=journal_.tasks.find(id);
        if(h==journal_.tasks.end()||h->second.type!=type||h->second.goals.size()!=local.size()||
           h->second.goals.find('x')!=std::string::npos)return true;
        return h->second.goals[0]!='1'||!delay(id,0,now);
    }
    // Two independently received server replies must agree. A repeated
    // render/frame read of the same bridge cache cannot create a grant.
    bool completed(const std::string& map,const std::string& id,unsigned type,
        unsigned size,unsigned index,const std::vector<std::string>& required,
        csce_story::Clock::time_point now=csce_story::Clock::now(),
        const std::string& local_root={})const{
        if(!enabled_||!host_||!sample_||now<sampled_||now<previous_at_||
           now-previous_at_>std::chrono::seconds(2)||
           now-sampled_>std::chrono::milliseconds(1800)||!supported_type(type)||
           index>=size||(!index&&(!root_ready(local_root)||local_root.size()!=size))||
           required.empty()||required.size()>128||
           journal_.map!=map||previous_.map!=map)return false;
        const auto agrees=[&](const csce_story::Journal& j){
            // A partial flag census can prove presence, never absence.
            // Every required positive condition must be in both replies.
            if(!j.complete||!j.flags_observed)return false;
            const auto h=j.tasks.find(id);
            if(h==j.tasks.end()||h->second.type!=type||h->second.goals.size()!=size||
               h->second.goals.find('x')!=std::string::npos||
               h->second.goals[0]=='0'||h->second.goals[index]!='2')return false;
            if(!index&&h->second.goals.find_first_not_of("2")!=std::string::npos)return false;
            for(const auto& flag:required)
                if(flag=="-"||!csce_story::token(flag)||!j.flags.count(flag))return false;
            return true;
        };
        return agrees(previous_)&&agrees(journal_);
    }
};
// Default only the global guest coordination instance to enabled; all
// grants are cleared in host/singleplayer/reset paths.
inline Gate gate{true};
}
