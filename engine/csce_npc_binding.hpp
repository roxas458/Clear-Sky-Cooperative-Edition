#pragma once
// Client-side confirmation of already-loaded, uniquely matched NPCs.
// Uses the indexed identity helpers installed by the 0.16.8 overlay.
#include "csce_native_npc.hpp"
#include "csce_ai_authority.hpp"
#include <set>
#include <chrono>
#include <map>
#include <string>
#include <vector>
#include <utility>

namespace csce_npc_binding {
using Clock=std::chrono::steady_clock;
using Entity=csce_native::Entity;
// Profile metadata is optional for legacy snapshots. Once either peer
// supplies it, a missing or incompatible static profile cannot authorize
// a native state or name change. Rank/reputation remain mutable.
inline bool compatible_profile(const csce_detail::Profile& a,const csce_detail::Profile& b){
    return (!a.present&&!b.present)||csce_detail::same_profile(a,b);
}
inline bool state_eligible(const Entity& local,const Entity& host){
    return (host.kind=="npc"||host.kind=="mutant")&&
        csce_native::identity(local,host)&&local.alive&&
        local.detail.extended&&host.detail.extended&&
        !local.detail.story&&!host.detail.story&&!local.detail.flags&&!host.detail.flags&&
        csce_adapter::valid(local)&&csce_adapter::valid(host)&&
        local.detail.squad==host.detail.squad&&local.detail.subgroup==host.detail.subgroup&&
        (host.kind!="npc"||compatible_profile(local.detail.profile,host.detail.profile))&&
        // Never infer death from absence. Only the existing native mutant
        // life-end path is supported; human death and resurrection are not.
        (host.alive||(host.kind=="mutant"&&host.detail.health<=.001f));
}
inline bool eligible(const Entity& local,const Entity& host){
    return state_eligible(local,host)&&host.alive;
}
// Human native navigation retains the checked target even when aligned.
inline bool managed_route(const Entity& local,const Entity& host){
    return host.kind=="npc"&&eligible(local,host)&&
        csce_ai_authority::route_candidate(local.x-host.x,local.y-host.y,local.z-host.z);
}
// A managed idle grant must not arrest position convergence prematurely.
inline bool position_aligned(const Entity& local,const Entity& host){
    const float dx=local.x-host.x,dy=local.y-host.y,dz=local.z-host.z;
    return csce_ai_authority::position_aligned(dx,dy,dz,
        local.kind=="npc"&&host.kind=="npc");
}
// Activity-only authorization is separate from ordinary AI ownership.
// A host script-control bit is admissible only for a stationary observed
// visual clip. The guest must remain unprotected and already aligned.
inline bool activity_eligible(const Entity& local,const Entity& host){
    return host.kind=="npc"&&local.kind=="npc"&&local.alive&&host.alive&&
        csce_native::identity(local,host)&&local.detail.extended&&host.detail.extended&&
        !local.detail.story&&!host.detail.story&&!local.detail.flags&&
        host.detail.flags==1&&
        csce_adapter::valid(local)&&csce_adapter::valid(host)&&
        local.detail.squad==host.detail.squad&&local.detail.subgroup==host.detail.subgroup&&
        compatible_profile(local.detail.profile,host.detail.profile)&&
        csce_rest_animation::clip_allowed(host.detail.rest_cycle)&&
        csce_rest_animation::stationary(host.detail.speed)&&
        csce_rest_animation::stationary(local.detail.speed)&&position_aligned(local,host);
}
inline bool props_eligible(const Entity& local,const Entity& host){
    csce_npc_props::Sections props;
    return host.kind=="npc"&&host.alive&&
        (eligible(local,host)||activity_eligible(local,host))&&
        csce_npc_props::decode(host.detail.props,props);
}
// Both movement decisions and presentation are derived from the same
// already-confirmed host binding. Visual-only never permits planner ownership.
inline csce_ai_authority::Mode authority_mode(const Entity& local,const Entity& host,bool confirmed,bool stationary){
    const bool ordinary=host.kind=="npc"&&eligible(local,host);
    return csce_ai_authority::mode(confirmed,ordinary,activity_eligible(local,host),
        position_aligned(local,host),stationary,managed_route(local,host));
}
inline bool presentation_eligible(const Entity& local,const Entity& host,bool scripted){
    return host.kind=="npc"&&(scripted?activity_eligible(local,host):eligible(local,host));
}
// Observed semantic state is not a script command. The transition plan
// grants only compatible presentation and native route/rest ownership.
enum class State { Local, Protected, Dialogue, Moving, Idle, Sitting, Sleeping,
    Transition, Music, Meal, Conversation, Gesture, Chores };
inline State observed_state(const Entity& e){
    using namespace csce_rest_animation;
    if(e.kind!="npc"||!e.alive||!e.detail.extended||e.detail.story)return State::Protected;
    if(e.detail.flags&4u)return State::Dialogue;
    if(e.detail.flags&~1u)return State::Protected;
    const auto& clip=e.detail.rest_cycle;
    if(!stationary(e.detail.speed)||
       (e.detail.locomotion&&e.detail.gait>1&&!specific_rest(clip)))return State::Moving;
    if(!clip_allowed(clip))return State::Idle;
    if(transition_allowed(clip))return State::Transition;
    switch(activity(clip)){
        case Activity::Music:return State::Music;
        case Activity::Meal:return State::Meal;
        case Activity::Conversation:return State::Conversation;
        case Activity::Gesture:return State::Gesture;
        case Activity::Chores:return State::Chores;
        default:break;
    }
    if(has_part(clip,"sleep")||has_part(clip,"sleeping"))return State::Sleeping;
    if(has_part(clip,"sit")||has_part(clip,"sitting")||has_part(clip,"campfire"))return State::Sitting;
    return State::Idle;
}
struct StatePlan {
    State state=State::Local;
    csce_ai_authority::Mode mode=csce_ai_authority::Mode::Local;
    bool animation=false,props=false,audio=false;
    uint64_t host_instance=0,local_instance=0;
};
inline StatePlan state_plan(const Entity& local,const Entity& host,bool confirmed,
        bool stationary_confirmed,bool clip_confirmed,bool props_confirmed){
    using Mode=csce_ai_authority::Mode;
    StatePlan plan;
    plan.state=observed_state(host);
    plan.host_instance=host.detail.instance;plan.local_instance=local.detail.instance;
    if(!confirmed||plan.state==State::Protected||plan.state==State::Dialogue)return plan;
    plan.mode=authority_mode(local,host,true,stationary_confirmed&&plan.state!=State::Moving);
    if(plan.mode==Mode::Local)return plan;
    plan.animation=clip_confirmed&&plan.state!=State::Moving&&
        csce_rest_animation::stationary(local.detail.speed)&&
        (plan.mode==Mode::Rest||plan.mode==Mode::Visual);
    plan.props=props_confirmed;
    plan.audio=true;
    return plan;
}
inline bool current_instance(const StatePlan& p,const Entity& local,const Entity& host){
    return p.host_instance==host.detail.instance&&p.local_instance==local.detail.instance;
}
// Count identities without appearance so a duplicate with a different
// model cannot authorize a name or state update on the wrong native object.
inline std::string base_key(const Entity& e){
    const auto& d=e.detail;
    if(!d.present||d.section=="-"||(!d.story&&d.name=="-"))return {};
    return e.level+"|"+e.kind+"|"+d.section+"|"+
        (d.story?"s:"+std::to_string(d.story):"n:"+d.name);
}
// An ordinary engine object name must not alias another section or kind
// in the same scope. The name shown to the player is deliberately excluded.
inline std::string native_name_key(const Entity& e){
    if(!e.detail.present||e.detail.name=="-")return {};
    return e.level+"|"+e.detail.name;
}
struct Binding {
    unsigned host_id=0,local_id=0,host_alive=0;
    bool stationary=false;
    float x=0,y=0,z=0,health=0;
    std::string display_name={};
    csce_detail::Profile profile={};
    bool locomotion=false;
    unsigned stance=0,gait=0;
    std::string rest_cycle;
    unsigned rest_phase=csce_rest_animation::unknown_phase;
    std::string props;
    State state=State::Local;
    uint64_t host_instance=0,local_instance=0;
    bool human=false;
    unsigned squad=0,subgroup=0;
};
inline bool same_instance(const Binding& a,const Binding& b){
    return a.host_instance==b.host_instance&&a.local_instance==b.local_instance;
}
// Locomotion observations are diagnostics and a conservative idle guard.
// They do not execute an animation, script, or NPC behavior graph.
inline bool resting(const Entity& e){
    return e.alive&&std::isfinite(e.detail.speed)&&e.detail.speed<.1f&&
        (!e.detail.locomotion||e.detail.gait==1||
            (e.kind=="npc"&&csce_rest_animation::specific_rest(e.detail.rest_cycle)));
}
struct BehaviorReport {
    unsigned compared=0,stance_diff=0,gait_diff=0,rest_diff=0,unknown=0;
    std::string text()const{
        return " | NPC locomotion "+std::to_string(compared)+" compared / "+
            std::to_string(unknown)+" unknown | stance diff "+std::to_string(stance_diff)+
            " gait diff "+std::to_string(gait_diff)+" rest diff "+std::to_string(rest_diff);
    }
};
struct Result {
    std::vector<csce_native::Match> confirmed,script_visual,props_visual;
    std::set<unsigned> stationary,health_confirmed,name_confirmed,profile_confirmed,rest_confirmed;
    std::map<unsigned,StatePlan> states;
    unsigned state_changed=0,activated=0,retired=0,rebound=0,route_recovered=0;
    uint64_t revision_gap=0;
    long long gap_age_ms=0;
    bool gap_history_cleared=false;
    const StatePlan* plan(unsigned id)const{const auto it=states.find(id);return it==states.end()?nullptr:&it->second;}
    const StatePlan* current_plan(const Entity& local,const Entity& host)const{
        const auto* state=plan(host.id);
        return state&&current_instance(*state,local,host)?state:nullptr;
    }
    unsigned pending=0,unmatched=0,excluded=0;
};
class Confirmations {
    unsigned owner=0;
    uint64_t revision=0;
    std::string map;
    Clock::time_point sampled{};
    std::map<std::string,Binding> prior,prior_visual,active_;
    // Identity-only evidence survives a short protected interval. It is
    // never an animation, health, name, or script authorization.
    struct RouteIdentity {Binding binding;Clock::time_point safe_at;};
    std::map<std::string,RouteIdentity> route_identity_;
    static bool route_identity_matches(const Binding& a,const Binding& b){
        return a.human&&b.human&&a.host_alive&&b.host_alive&&
            a.host_instance&&a.local_instance&&same_instance(a,b)&&
            a.host_id==b.host_id&&a.local_id==b.local_id&&a.squad==b.squad&&a.subgroup==b.subgroup&&
            compatible_profile(a.profile,b.profile);
    }
    unsigned guest_only_=0,model_mismatch_=0,profile_mismatch_=0;
    BehaviorReport behavior_;
public:
    void clear(){owner=0;revision=0;map.clear();sampled={};prior.clear();prior_visual.clear();active_.clear();route_identity_.clear();guest_only_=model_mismatch_=profile_mismatch_=0;behavior_={};}
    const BehaviorReport& behavior()const{return behavior_;}
    unsigned guest_only()const{return guest_only_;}
    unsigned model_mismatch()const{return model_mismatch_;}
    unsigned profile_mismatch()const{return profile_mismatch_;}
    Result update(unsigned h,uint64_t rev,const std::string& scope,
        const std::map<unsigned,Entity>& remote,const std::vector<Entity>& local,
        Clock::time_point now=Clock::now()){
        Result result;
        if(!h||!rev||!csce_adapter::token(scope)){clear();return result;}
        if(owner==h&&scope==map&&rev>revision&&now>=sampled){
            result.revision_gap=rev-revision;
            result.gap_age_ms=std::chrono::duration_cast<std::chrono::milliseconds>(now-sampled).count();
        }
        // A delayed duplicate must never reset the revision watermark.
        // New owner/map or a monotonic-clock reset starts a new identity scope.
        if(h!=owner||scope!=map||now<sampled)clear();
        if(owner&&rev<=revision)return result;
        // The live bridge coalesces snapshots. Build 79's guest log shows
        // 90 gaps of two revisions and one gap of three; every gap dropped
        // all confirmations. Keep evidence only for instance-tagged humans
        // across a short gap, and revalidate exact identity/profile/instance
        // against the new snapshot below. Legacy/mutant bindings still need
        // contiguous revisions. Observed absence, ambiguity or instance
        // reuse continues to retire authority immediately.
        // The same freshness bound applies even to a contiguous but
        // delayed observation. Preserve active_ solely to count retirements;
        // it cannot supply evidence for a new plan.
        if(owner&&(rev-revision>3||now-sampled>std::chrono::milliseconds(csce_ai_authority::route_lease_ms))){
            result.gap_history_cleared=true;
            prior.clear();prior_visual.clear();route_identity_.clear();
        }else if(owner&&rev-revision!=1){
            const auto retain=[](auto& entries){
                for(auto it=entries.begin();it!=entries.end();){
                    if(!it->second.human||!it->second.host_instance||!it->second.local_instance||!it->second.host_alive)
                        it=entries.erase(it);
                    else ++it;
                }
            };
            retain(prior);retain(prior_visual);
        }
        // Count ambiguity across all groups, including dead and excluded NPCs.
        // Never bind two local objects to one host ID or use proximity as identity.
        csce_native::IdentityIndex hosts,guests;
        std::map<std::string,unsigned> host_base,guest_base,host_names,guest_names;
        std::map<unsigned,unsigned> host_ids,guest_ids;
        std::map<std::string,const Entity*> guest_by_base;
        // Count every row, including excluded/dead objects, in a single
        // traversal per peer. Preserve every original ambiguity check.
        for(const auto& item:remote){
            const auto& e=item.second;
            hosts.add(e,false);
            const auto name=native_name_key(e);
            if(!name.empty())++host_names[name];
            ++host_ids[e.id];
            const auto base=base_key(e);
            if(!base.empty())++host_base[base];
        }
        for(const auto& e:local){
            guests.add(e,false);
            const auto name=native_name_key(e);
            if(!name.empty())++guest_names[name];
            ++guest_ids[e.id];
            const auto base=base_key(e);
            if(!base.empty()){++guest_base[base];guest_by_base[base]=&e;}
        }
        // A missing key is a zero count, not a reason to allocate another
        // tree node during the read-only matching and diagnostics pass.
        const auto count=[](const auto& rows,const auto& key){
            const auto it=rows.find(key);
            return it==rows.end()?0u:it->second;
        };
        model_mismatch_=profile_mismatch_=0;
        for(const auto& item:remote){
            const auto& e=item.second;const auto k=base_key(e);
            if((e.kind!="npc"&&e.kind!="mutant")||e.level!=scope||k.empty()||
                count(host_base,k)!=1||count(guest_base,k)!=1)continue;
            const auto& d=guest_by_base.at(k)->detail;
            if(e.detail.model!="-"&&d.model!="-"&&e.detail.model!=d.model)++model_mismatch_;
            if(e.kind=="npc"&&e.detail.profile.present&&d.profile.present&&
                !csce_detail::same_profile(e.detail.profile,d.profile))++profile_mismatch_;
        }
        // Diagnostic only: a local unique exact identity not seen in this
        // host sample may still exist outside its loaded scope or coverage.
        // Never authorize deletion from this count.
        guest_only_=0;
        for(const auto& e:local){
            if((e.kind!="npc"&&e.kind!="mutant")||e.level!=scope)continue;
            const auto key=csce_native::identity_key(e,false);
            if(!key.empty()&&guests.unique(key)==&e&&!hosts.rows.count(key))++guest_only_;
        }
        behavior_={};
        std::map<std::string,Binding> next,next_visual,next_active;
        std::map<std::string,RouteIdentity> next_route_identity;
        for(const auto& item:remote){
            const auto& a=item.second;
            if(a.kind!="npc"&&a.kind!="mutant")continue;
            const auto key=csce_native::identity_key(a,false);
            const auto* b=guests.unique(key);
            const auto base=base_key(a),name=native_name_key(a);
            if(item.first!=a.id||count(host_ids,a.id)!=1||(b&&count(guest_ids,b->id)!=1)||
               (!name.empty()&&(count(host_names,name)!=1||count(guest_names,name)!=1))||
               key.empty()||base.empty()||count(host_base,base)!=1||count(guest_base,base)!=1||
               a.level!=scope||hosts.unique(key)!=&a||!b||!b->id||!item.first){
                ++result.unmatched;continue;
            }
            const Binding binding{item.first,b->id,a.alive,resting(a),a.x,a.y,a.z,
                a.detail.health,a.detail.display_name,a.detail.profile,
                a.detail.locomotion,a.detail.stance,a.detail.gait,a.detail.rest_cycle,a.detail.rest_phase,a.detail.props,observed_state(a),a.detail.instance,b->detail.instance,a.kind=="npc",a.detail.squad,a.detail.subgroup};
            if(activity_eligible(*b,a)){
                next_visual.emplace(key,binding);
                const auto old_visual=prior_visual.find(key);
                if(old_visual!=prior_visual.end()){
                    const auto& p=old_visual->second;
                    if(p.host_id==binding.host_id&&p.local_id==binding.local_id&&same_instance(p,binding)&&
                       compatible_profile(p.profile,binding.profile)&&props_eligible(*b,a)&&
                       csce_npc_props::confirmed(p.props,binding.props))
                        result.props_visual.push_back({binding.host_id,binding.local_id});
                    if(p.host_id==binding.host_id&&p.local_id==binding.local_id&&same_instance(p,binding)&&
                       compatible_profile(p.profile,binding.profile)&&
                       csce_ai_authority::settled(p.x,p.y,p.z,binding.x,binding.y,binding.z)&&
                       csce_rest_animation::confirmed(p.rest_cycle,binding.rest_cycle,p.rest_phase,binding.rest_phase))
                        result.script_visual.push_back({binding.host_id,binding.local_id});
                    if(p.host_id==binding.host_id&&p.local_id==binding.local_id&&same_instance(p,binding)&&compatible_profile(p.profile,binding.profile)){
                        const bool clip=csce_ai_authority::settled(p.x,p.y,p.z,binding.x,binding.y,binding.z)&&
                            csce_rest_animation::confirmed(p.rest_cycle,binding.rest_cycle,p.rest_phase,binding.rest_phase);
                        auto plan=state_plan(*b,a,true,false,clip,csce_npc_props::confirmed(p.props,binding.props));
                        if(!clip){plan.animation=false;plan.audio=false;}
                        result.states.emplace(binding.host_id,plan);
                        if(plan.mode!=csce_ai_authority::Mode::Local)next_active.emplace(key,binding);
                        if(p.state!=binding.state)++result.state_changed;
                    }
                }
            }
            const auto remembered=route_identity_.find(key);
            // Retain identity only through an observed, unique, living,
            // same-instance non-story pair. Missing, ambiguous, changed
            // profile/squad or dead observations erase the evidence.
            const bool identifiable=a.kind=="npc"&&a.alive&&b->alive&&
                a.detail.extended&&b->detail.extended&&!a.detail.story&&!b->detail.story&&
                a.detail.instance&&b->detail.instance&&
                csce_native::identity(*b,a)&&csce_adapter::valid(*b)&&csce_adapter::valid(a)&&
                a.detail.squad==b->detail.squad&&a.detail.subgroup==b->detail.subgroup&&
                compatible_profile(a.detail.profile,b->detail.profile);
            const bool recent=identifiable&&remembered!=route_identity_.end()&&
                route_identity_matches(remembered->second.binding,binding)&&
                now>=remembered->second.safe_at&&
                now-remembered->second.safe_at<=std::chrono::milliseconds(csce_ai_authority::route_lease_ms);
            if(!state_eligible(*b,a)){
                if(recent)next_route_identity.emplace(key,remembered->second);
                ++result.excluded;continue;
            }
            next.emplace(key,binding);
            const auto old=prior.find(key);
            if(old!=prior.end()&&old->second.host_id==binding.host_id&&old->second.local_id==binding.local_id&&old->second.host_alive==binding.host_alive&&same_instance(old->second,binding)&&
               (a.kind!="npc"||compatible_profile(old->second.profile,binding.profile))){
                result.confirmed.push_back({binding.host_id,binding.local_id});
                const auto& p=old->second;
                if(props_eligible(*b,a)&&csce_npc_props::confirmed(p.props,binding.props))
                    result.props_visual.push_back({binding.host_id,binding.local_id});
                if(a.kind=="npc"&&binding.host_alive&&!binding.display_name.empty()&&
                   p.display_name==binding.display_name&&csce_detail::display_name_ok(binding.display_name))
                    result.name_confirmed.insert(binding.host_id);
                if(a.kind=="npc"&&binding.host_alive&&csce_detail::same_profile(b->detail.profile,binding.profile)&&
                   csce_detail::equal_profile(p.profile,binding.profile)&&csce_detail::profile_ok(binding.profile))
                    result.profile_confirmed.insert(binding.host_id);
                if(binding.host_alive&&std::abs(p.health-binding.health)<=.025f)
                    result.health_confirmed.insert(binding.host_id);
                if(a.kind=="npc"&&a.alive){
                    if(a.detail.locomotion&&b->detail.locomotion&&
                       a.detail.stance&&b->detail.stance&&a.detail.gait&&b->detail.gait){
                        ++behavior_.compared;
                        if(a.detail.stance!=b->detail.stance)++behavior_.stance_diff;
                        if(a.detail.gait!=b->detail.gait)++behavior_.gait_diff;
                        if(resting(a)!=resting(*b))++behavior_.rest_diff;
                    }else ++behavior_.unknown;
                }
                const bool stable_clip=a.kind=="npc"&&
                    csce_rest_animation::specific_rest(binding.rest_cycle)&&
                    csce_rest_animation::confirmed(p.rest_cycle,binding.rest_cycle,p.rest_phase,binding.rest_phase);
                const bool stable_pose=stable_clip||
                    csce_rest_animation::seated_handover(p.rest_cycle,binding.rest_cycle)||(p.locomotion==binding.locomotion&&
                    (!binding.locomotion||(p.stance==binding.stance&&p.gait==binding.gait)));
                if(p.stationary&&binding.stationary&&stable_pose&&
                   csce_ai_authority::settled(p.x,p.y,p.z,binding.x,binding.y,binding.z))
                    result.stationary.insert(binding.host_id);
                if(a.kind=="npc"&&result.stationary.count(binding.host_id)&&
                   csce_rest_animation::confirmed(p.rest_cycle,binding.rest_cycle,p.rest_phase,binding.rest_phase)&&
                   csce_rest_animation::stationary(a.detail.speed))
                    result.rest_confirmed.insert(binding.host_id);
                if(a.kind=="npc"){
                    result.states[binding.host_id]=state_plan(*b,a,true,
                        result.stationary.count(binding.host_id)!=0,
                        result.rest_confirmed.count(binding.host_id)!=0,
                        csce_npc_props::confirmed(p.props,binding.props));
                    if(result.states.at(binding.host_id).mode!=csce_ai_authority::Mode::Local)
                        next_active.emplace(key,binding);
                    if(p.state!=binding.state)++result.state_changed;
                }
                if(identifiable)next_route_identity.emplace(key,RouteIdentity{binding,now});
            }else if(recent&&managed_route(*b,a)){
                // A fresh safe observation can reacquire only the native
                // route after protection clears. Do not compare stale poses.
                StatePlan route;
                route.state=observed_state(a);route.mode=csce_ai_authority::Mode::Route;
                route.host_instance=binding.host_instance;route.local_instance=binding.local_instance;
                result.states[binding.host_id]=route;
                result.confirmed.push_back({binding.host_id,binding.local_id});
                next_active.emplace(key,binding);
                next_route_identity.emplace(key,RouteIdentity{binding,now});
                ++result.route_recovered;
            }else ++result.pending;
        }
        // Absence is retirement of network authority, never evidence of death.
        for(const auto& old:active_){
            const auto n=next_active.find(old.first);
            if(n==next_active.end()||!same_instance(old.second,n->second)||
               old.second.host_id!=n->second.host_id||old.second.local_id!=n->second.local_id)
                ++result.retired;
        }
        for(const auto& n:next_active){
            const auto old=active_.find(n.first);
            if(old==active_.end()||!same_instance(old->second,n.second)||
               old->second.host_id!=n.second.host_id||old->second.local_id!=n.second.local_id)
                ++result.activated;
        }
        // Count observed reuse even before a new binding is confirmed.
        for(const auto& n:next){
            const auto old=prior.find(n.first);
            if(old!=prior.end()&&(!same_instance(old->second,n.second)||
               old->second.host_id!=n.second.host_id||old->second.local_id!=n.second.local_id))
                ++result.rebound;
        }
        for(const auto& n:next_visual){
            const auto old=prior_visual.find(n.first);
            if(old!=prior_visual.end()&&(!same_instance(old->second,n.second)||
               old->second.host_id!=n.second.host_id||old->second.local_id!=n.second.local_id))
                ++result.rebound;
        }
        active_=std::move(next_active);route_identity_=std::move(next_route_identity);
        owner=h;map=scope;revision=rev;sampled=now;prior=std::move(next);prior_visual=std::move(next_visual);
        return result;
    }
};
}
