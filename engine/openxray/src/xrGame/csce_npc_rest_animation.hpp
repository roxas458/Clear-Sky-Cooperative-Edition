#ifndef CST_NPC_REST_ANIMATION_HPP_INCLUDED
#define CST_NPC_REST_ANIMATION_HPP_INCLUDED
#include <string>
#include <cmath>
#include <algorithm>
#include "csce_finite_replay.hpp"
namespace csce_rest_animation {
// Classification of observed visual motion names, never a script command.
enum class Activity { None, Music, Meal, Conversation, Gesture, Chores };
inline bool name_valid(const std::string& name){
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    return true;
}
inline bool has_part(const std::string& name,const std::string& token){
    std::size_t i=0;
    while((i=name.find(token,i))!=std::string::npos){
        const auto end=i+token.size();
        if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
        ++i;
    }
    return false;
}
inline bool blocked_motion(const std::string& name){
    const auto part=[&](const char* token){return has_part(name,token);};
    for(const char* forbidden:{"attack","reload","fire","shoot","death","dead","walk","run","jump","damage","turn","aim","draw","holster","strap","unstrap","hit","critical","panic","throw","grenade","weapon"})
        if(part(forbidden))return true;
    return false;
}
inline Activity activity(const std::string& name){
    if(!name_valid(name)||blocked_motion(name))return Activity::None;
    const auto part=[&](const char* token){return has_part(name,token);};
    if(part("guitar")||part("harmonica")||part("accordion")||part("music"))return Activity::Music;
    if(part("eat")||part("eating")||part("drink")||part("drinking")||part("food")||part("meal"))return Activity::Meal;
    if(part("talk")||part("talking")||part("chat")||part("conversation")||part("listen"))return Activity::Conversation;
    if(part("gesture")||part("hello")||part("wave")||part("point")||part("nod"))return Activity::Gesture;
    if(part("repair")||part("work")||part("working")||part("wash")||part("sweep"))return Activity::Chores;
    return Activity::None;
}
inline bool activity_transition(const std::string& name){
    if(activity(name)==Activity::None)return false;
    for(const char* token:{"begin","end","start","stop","enter","exit"})
        if(has_part(name,token))return true;
    return false;
}
inline bool allowed(const std::string& name){
    if(blocked_motion(name))return false;
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    const auto part=[&](const std::string& token){
        std::size_t i=0;
        while((i=name.find(token,i))!=std::string::npos){
            const auto end=i+token.size();
            if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
            ++i;
        }
        return false;
    };
    if(part("attack")||part("reload")||part("fire")||part("death")||part("dead")||
       part("walk")||part("run")||part("jump")||part("damage")||part("turn")||
       part("begin")||part("end")||part("start")||part("stop")||part("enter")||part("exit"))return false;
    return part("sit")||part("sitting")||part("sleep")||part("sleeping")||part("rest")||
           part("campfire")||part("idle")||activity(name)!=Activity::None;
}
inline bool stationary(float speed){return std::isfinite(speed)&&speed>=0&&speed<.1f;}
// A zero sampled speed alone cannot authorize full-body idle playback:
// the native scheduler can already be preparing the next walking route.
inline bool rest_motion_ready(bool current_stand,bool target_stand,bool goal_reached,float speed,
    bool parked_route=false,bool continuing=false){
    const bool speed_ready=stationary(speed)||(parked_route&&continuing&&
        std::isfinite(speed)&&speed>=0.f&&speed<.15f);
    return current_stand&&(target_stand||parked_route)&&goal_reached&&speed_ready;
}
// A transient locomotion interruption can retain finite occurrence history,
// but only within the still-valid grant and without any native owner.
inline bool retain_interrupted_grant(bool lease_current,bool model_ready,bool native_safe,
    bool native_owner,bool motion_ready){
    return lease_current&&model_ready&&native_safe&&!native_owner&&!motion_ready;
}
// Do not suppress native planner progress while a queued transition is
// starting/finishing, or while a native callback/controller owns the pose.
// A live, non-finite, callback-free stationary loop is not a transition.
inline bool native_transition_pending(bool queued,bool root,bool callback_pending,
    bool global_owner,bool live_front,bool finite){
    return root||callback_pending||global_owner||(queued&&(!live_front||finite));
}
inline bool native_release_preserves_pairs(bool native_owner,bool native_transition){
    return native_owner||native_transition;
}
// Native Clear Sky names observed in Build 80. Only numeric sit/idle
// posture variants are accepted, not arbitrary actions with an idle suffix.
inline bool posture_variant(const std::string& name,bool allow_idle){
    if(!name_valid(name))return false;
    size_t p=0;
    const auto take=[&](const char* token){
        const std::string prefix(token);
        if(name.compare(p,prefix.size(),prefix)!=0)return false;
        p+=prefix.size();return true;
    };
    const auto digits=[&](){
        const auto start=p;
        while(p<name.size()&&name[p]>='0'&&name[p]<='9')++p;
        return p>start;
    };
    if(!take("sit_")&&!(allow_idle&&take("idle_")))return false;
    if(take("idle_"))return digits()&&p==name.size();
    if(!digits()||!take("_"))return false;
    take("lazy_");
    return take("idle_")&&digits()&&p==name.size();
}
inline bool posture_endpoint(const std::string& name){
    if(posture_variant(name,true))return true;
    size_t p=name.rfind("sit_",0)==0?4:name.rfind("idle_",0)==0?5:0;
    if(!p||p>=name.size())return false;
    for(;p<name.size();++p)if(name[p]<'0'||name[p]>'9')return false;
    return true;
}
inline bool posture_transition(const std::string& name){
    if(!name_valid(name)||blocked_motion(name)||!has_part(name,"sit"))return false;
    const auto pos=name.find("_to_");
    return pos!=std::string::npos&&posture_endpoint(name.substr(0,pos))&&
        posture_endpoint(name.substr(pos+4));
}
// A pending observation may hold an existing seated pose only when both
// endpoints are seated. Never bridge a transition to standing or an action.
inline bool seated_posture(const std::string& name){
    if(posture_variant(name,false))return true;
    const auto to=name.find("_to_");
    return posture_transition(name)&&name.compare(0,4,"sit_")==0&&
        name.compare(to+4,4,"sit_")==0;
}
inline bool seated_handover(const std::string& from,const std::string& to){
    return seated_posture(from)&&seated_posture(to);
}
// A completed transition into a seated pose may bridge the next seated
// observation, but never a standing exit or an unfinished root motion.
inline bool seated_arrival_handover(const std::string& from,const std::string& to,unsigned phase){
    const auto split=from.find("_to_");
    return phase>=950&&phase<1000&&posture_transition(from)&&split!=std::string::npos&&
        from.compare(split+4,4,"sit_")==0&&seated_posture(to);
}
// Build 86: compatible native seated playback is already a valid visual
// posture. Never replace a live script callback or a movement controller.
inline bool native_seated_agreement(const std::string& local,const std::string& host){
    return posture_variant(local,false)&&posture_variant(host,false);
}
// Only a finite seated idle or seated-to-seated transition may retain its
// last visual frame. No hold for standing, activity, or root-motion clips.
inline bool terminal_seated_hold(const std::string& clip,bool finite,bool already_complete){
    return finite&&!already_complete&&seated_posture(clip);
}
// Optional one-shot transition names; require an explicitly resting family
// and a transition marker. A local motion definition must also be stop-at-end.
inline bool transition_allowed(const std::string& name){
    if(blocked_motion(name))return false;
    if(name.empty()||name.size()>64)return false;
    for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
    const auto part=[&](const std::string& token){
        std::size_t i=0;
        while((i=name.find(token,i))!=std::string::npos){
            const auto end=i+token.size();
            if((i==0||name[i-1]=='_')&&(end==name.size()||name[end]=='_'||(name[end]>='0'&&name[end]<='9')))return true;
            ++i;
        }
        return false;
    };
    if(part("attack")||part("reload")||part("fire")||part("death")||part("dead")||
       part("walk")||part("run")||part("jump")||part("damage")||part("turn"))return false;
    return posture_transition(name)||activity_transition(name)||((part("sit")||part("sitting")||part("sleep")||part("sleeping")||part("rest")||part("campfire"))&&
           (part("begin")||part("end")||part("start")||part("stop")||part("enter")||part("exit")));
}
inline bool clip_allowed(const std::string& name){return allowed(name)||transition_allowed(name);}
// A specific stationary full-body activity is stronger evidence than
// a stale target gait. Generic "idle" alone is not sufficient.
inline bool specific_rest(const std::string& clip){
    if(!clip_allowed(clip))return false;
    return has_part(clip,"sit")||has_part(clip,"sitting")||
        has_part(clip,"sleep")||has_part(clip,"sleeping")||
        has_part(clip,"rest")||has_part(clip,"campfire")||
        activity(clip)!=Activity::None;
}
// StopAtEnd is also used by finite seated idle variants in Clear Sky.
// Do not infer looping behavior from the name. Both peers still validate
// their local motion definition, and FX/root movers remain prohibited.
inline bool definition_allowed(const std::string& clip,bool once,bool fx,bool root,bool no_mix){
    if(fx||root)return false;
    if(no_mix&&(once||!specific_rest(clip)))return false;
    if(once)return transition_allowed(clip)||posture_variant(clip,false);
    return allowed(clip)&&!transition_allowed(clip);
}
// Advance the independent CST blend even when all native animation pairs
// have been reset and no local script callback requests a track update.
inline bool tracks_required(bool native_requested,bool cst_playing){
    return native_requested||cst_playing;
}
// A newly acquired specific resting pose replaces stale locomotion blends
// in its owned native partitions. Ordinary local transitions stay blended.
inline bool mix_rest(bool first,bool specific,bool no_mix){
    return !no_mix&&!(first&&specific);
}
inline bool phase_valid(unsigned phase){return phase<=unknown_phase;}
inline unsigned sample_phase(float current,float total,bool once){
    if(!std::isfinite(current)||!std::isfinite(total)||current<0||total<=.001f)return unknown_phase;
    const float value=once?(std::min)(current/total, .999f):std::fmod(current,total)/total;
    return (std::min)(999u,static_cast<unsigned>(value*1000.f));
}
inline bool confirmed(const std::string& previous,const std::string& current,
                      unsigned old_phase=unknown_phase,unsigned phase=unknown_phase){
    if(previous!=current||!clip_allowed(current)||!phase_valid(old_phase)||!phase_valid(phase))return false;
    if(transition_allowed(current))
        return old_phase<unknown_phase&&phase<unknown_phase&&phase>=old_phase;
    return true;
}
// Normalized time correction. Loop phases take the shortest circular path;
// finite transitions never wrap or move backwards. Only fresh grants apply it.
inline float correction(float local,unsigned remote,bool once,bool first){
    if(!std::isfinite(local)||local<0||local>=1||remote>=unknown_phase)return 0.f;
    float delta=static_cast<float>(remote)/1000.f-local;
    if(once&&delta<0)return 0.f;
    if(!once){
        if(delta>.5f)delta-=1.f;
        if(delta<-.5f)delta+=1.f;
    }
    // Do not chase tiny network/quantization jitter on a running loop.
    // First alignment and forward-only finite transitions are unchanged.
    if(!first&&!once&&std::abs(delta)<.025f)return 0.f;
    return first?delta:(std::max)(-.08f,(std::min)(.08f,delta));
}
}
#endif // CST_NPC_REST_ANIMATION_HPP_INCLUDED
