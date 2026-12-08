// Visual-only playback, separate from local script queue and callbacks.
#include "csce_npc_rest_animation.hpp"
#include "csce_ai_authority.hpp"
#include "xrCore/Animation/Motion.hpp"
namespace {
bool cst_rest_definition(const std::string& name,const CMotionDef* def){
    return def&&csce_rest_animation::definition_allowed(name,
        (def->flags&esmStopAtEnd)!=0,(def->flags&esmFX)!=0,
        (def->flags&esmRootMover)!=0,(def->flags&esmNoMix)!=0);
}
// Validate the pointer against the live partition list before dereferencing it.
const CBlend* cst_live_rest_blend(IKinematicsAnimated& model,const CStalkerAnimationPair& pair){
    if(!pair.blend()||!pair.animation())return nullptr;
    for(u16 part=0;part<MAX_PARTS;++part)
        for(u32 n=0;n<model.LL_PartBlendsCount(part);++n){
            auto* blend=model.LL_PartBlend(part,n);
            if(blend==pair.blend()&&blend->motionID==pair.animation()&&
               blend->blend_state()==CBlend::eAccrue)return blend;
        }
    return nullptr;
}
}
bool CStalkerAnimationManager::cst_native_transition_pending() const{
    const bool queued=!m_script_animations.empty();
    const bool pending=m_call_script_callback||m_call_global_callback;
    const bool global_owner=m_global_selector||m_global_callback||m_global_modifier;
    if(!queued)return csce_rest_animation::native_transition_pending(false,false,pending,global_owner,false,false);
    const auto& front=m_script_animations.front();
    const bool root=front.use_movement_controller();
    const auto motion=front.animation();
    const bool live=m_skeleton_animated&&motion&&m_script.animation()==motion&&
        cst_live_rest_blend(*m_skeleton_animated,m_script);
    const auto* def=m_skeleton_animated&&motion?m_skeleton_animated->LL_GetMotionDef(motion):nullptr;
    return csce_rest_animation::native_transition_pending(true,root,pending,global_owner,live,
        !def||(def->flags&esmStopAtEnd)!=0);
}
std::string CStalkerAnimationManager::cst_rest_sample(unsigned& phase) const{
    phase=csce_rest_animation::unknown_phase;
    const auto log_sample=[&](const char* reason,const char* clip,unsigned flags){
        const auto now=Device.dwTimeGlobal;
        if(m_cst_rest_sample_log_at&&now-m_cst_rest_sample_log_at<8000)return;
        m_cst_rest_sample_log_at=now;
        Msg("[CSCE NPC rest sample] native=%u name=%s clip=%s flags=%u script=%u result=%s",
            object().ID(),object().cName().c_str(),clip,flags,
            m_script_animations.empty()?0u:1u,reason);
    };
    if(!m_skeleton_animated||!object().g_Alive())return {};
    if(object().animation_movement_controlled()){
        log_sample("root_controller","-",0);return {};
    }
    const CStalkerAnimationPair* pair=nullptr;
    if(!m_script_animations.empty()&&!m_script_animations.front().use_movement_controller())pair=&m_script;
    else if(m_script_animations.empty())pair=&m_global;
    if(!pair){log_sample("script_movement","-",0);return {};}
    const auto* blend=cst_live_rest_blend(*m_skeleton_animated,*pair);
    if(!blend){
        if(!m_script_animations.empty()||pair->animation())log_sample("no_live_blend","-",0);
        return {};
    }
    const auto motion=pair->animation();
    // LL_MotionDefName_dbg is DEBUG-only. Use the public motion map in all builds.
    if(motion.slot>=m_skeleton_animated->LL_MotionsSlotCount())return {};
    const auto& slot=m_skeleton_animated->LL_MotionsSlot(motion.slot);
    const auto* names=slot.motion_map();
    if(!names)return {};
    for(const auto& row:*names){
        if(row.second!=motion.idx)continue;
        const char* name=row.first.c_str();
        if(!name)continue;
        std::string value(name);
        if(m_skeleton_animated->ID_Cycle_Safe(name)!=motion)continue;
        const auto* def=m_skeleton_animated->LL_GetMotionDef(motion);
        if(!cst_rest_definition(value,def)){
            log_sample("definition_rejected",name,def?unsigned(def->flags):0u);
            continue;
        }
        phase=csce_rest_animation::sample_phase(blend->timeCurrent,blend->timeTotal,
            (def->flags&esmStopAtEnd)!=0);
        if((def->flags&esmStopAtEnd)&&phase==csce_rest_animation::unknown_phase)return {};
        if(csce_rest_animation::specific_rest(value))
            log_sample("observed",name,unsigned(def->flags));
        return value;
    }
    return {};
}
bool CStalkerAnimationManager::cst_rest_motion_ready() const{
    auto& movement=object().movement();
    const auto* goal=movement.cst_exact_goal();
    const auto& at=object().Position();
    const bool reached=!goal||csce_ai_authority::position_aligned(at.x-goal->x,at.y-goal->y,at.z-goal->z,true);
    return csce_rest_animation::rest_motion_ready(
        movement.movement_type()==MonsterSpace::eMovementTypeStand,
        movement.target_movement_type()==MonsterSpace::eMovementTypeStand,
        reached,std::abs(movement.speed()),goal&&reached&&object().cst_rest_parked(),
        m_cst_rest_playing);
}
bool CStalkerAnimationManager::cst_rest_grant(const std::string& name,unsigned phase){
    const auto reject=[&](const char* reason){
        const auto now=Device.dwTimeGlobal;
        if(!m_cst_rest_grant_log_at||now-m_cst_rest_grant_log_at>=8000){
            m_cst_rest_grant_log_at=now;
            Msg("[CSCE NPC rest receive] native=%u name=%s clip=%s result=%s",
                object().ID(),object().cName().c_str(),name.c_str(),reason);
        }
        return false;
    };
    if(!m_skeleton_animated||!object().cst_can_follow())return reject("native_guard");
    if(object().animation_movement_controlled())return reject("root_controller");
    if(!csce_rest_animation::clip_allowed(name)||!csce_rest_animation::phase_valid(phase))return reject("invalid_clip");
    if(!cst_rest_motion_ready())return reject("locomotion_pending");
    // A native seated script that is already presenting a compatible idle
    // must keep its own callback and queue. Acknowledge only observed
    // posture agreement; do not pretend its exact clip or phase is replicated.
    if(!m_script_animations.empty()||m_global_selector||m_global_callback||m_global_modifier){
        unsigned native_phase=csce_rest_animation::unknown_phase;
        const auto native=cst_rest_sample(native_phase);
        if(csce_rest_animation::native_seated_agreement(native,name)){
            const auto now=Device.dwTimeGlobal;
            if(!m_cst_rest_grant_log_at||now-m_cst_rest_grant_log_at>=8000){
                m_cst_rest_grant_log_at=now;
                Msg("[CSCE NPC rest receive] native=%u name=%s clip=%s local=%s result=native_seated_agreement",
                    object().ID(),object().cName().c_str(),name.c_str(),native.c_str());
            }
            cst_rest_reset();
            return true;
        }
        // Keep script/global owner protection, but distinguish the cause
        // rather than folding all four ownership cases into one message.
        return reject(!m_script_animations.empty()?"local_script_owner":
            m_global_selector?"local_global_selector":
            m_global_callback?"local_global_callback":"local_global_modifier");
    }
    const auto motion=m_skeleton_animated->ID_Cycle_Safe(name.c_str());
    if(!motion)return reject("missing_local_motion");
    const auto* def=m_skeleton_animated->LL_GetMotionDef(motion);
    if(!cst_rest_definition(name,def))return reject("definition_rejected");
    if((def->flags&esmStopAtEnd)&&phase==csce_rest_animation::unknown_phase)return reject("unknown_finite_phase");
    const bool new_occurrence=m_cst_rest_replay.observe(name,phase,(def->flags&esmStopAtEnd)!=0);
    if(new_occurrence&&m_cst_rest_playing){
        // The host may start the same finite motion before the guest blend
        // disappears. Reset the native pair so first-phase alignment runs.
        m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
        m_cst_rest_playing=false;
    }
    if(m_cst_rest_name!=name)
        Msg("[CSCE NPC activity] native id=%u clip=%s phase=%u",object().ID(),name.c_str(),phase);
    m_cst_rest_name=name;
    // Finite playback must use the phase accepted by the occurrence tracker,
    // including the first alignment after a transient local interruption.
    m_cst_rest_phase=(def->flags&esmStopAtEnd)?m_cst_rest_replay.accepted_phase():phase;
    m_cst_rest_phase_pending=true;
    m_cst_rest_wait_fresh=false;
    m_cst_rest_epoch=csce_ai_authority::current();
    m_cst_rest_until=Device.dwTimeGlobal+csce_ai_authority::hold_lease_ms;
    return true;
}
bool CStalkerAnimationManager::cst_rest_continue(const std::string& next){
    const auto epoch=csce_ai_authority::current();
    if(!m_cst_rest_playing)return false;
    const auto now=Device.dwTimeGlobal;
    const auto* blend=m_skeleton_animated?cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair):nullptr;
    const unsigned live_phase=blend?csce_rest_animation::sample_phase(blend->timeCurrent,blend->timeTotal,true):
        csce_rest_animation::unknown_phase;
    const auto* def=blend?m_skeleton_animated->LL_GetMotionDef(blend->motionID):nullptr;
    const bool same_loop=csce_rest_animation::same_loop_handover(m_cst_rest_name,next,
        blend&&blend->channel==0&&!blend->Callback,cst_rest_definition(m_cst_rest_name,def),
        def&&(def->flags&esmStopAtEnd));
    const char* reason=m_cst_rest_epoch+1!=epoch?"generation_gap":
        !csce_ai_authority::time_valid(m_cst_rest_until,now)?"deadline":
        cst_native_transition_pending()?"native_transition":
        !object().cst_can_follow()||object().animation_movement_controlled()?"native_guard":
        !m_script_animations.empty()||m_global_selector||m_global_callback||m_global_modifier?"native_owner":
        !cst_rest_motion_ready()?"locomotion_pending":
        !(same_loop||csce_rest_animation::seated_handover(m_cst_rest_name,next)||
          (csce_rest_animation::seated_arrival_handover(m_cst_rest_name,next,m_cst_rest_phase)&&
           csce_rest_animation::seated_arrival_handover(m_cst_rest_name,next,live_phase)))?"posture_changed":nullptr;
    if(reason){
        if(!m_cst_rest_grant_log_at||now-m_cst_rest_grant_log_at>=8000){
            m_cst_rest_grant_log_at=now;
            Msg("[CSCE NPC rest handover] native=%u from=%s to=%s result=%s",
                unsigned(object().ID()),m_cst_rest_name.c_str(),next.c_str(),reason);
        }
        return false;
    }
    // Keep only the already playing blend until its original deadline.
    // A changed motion still needs two observations and local validation.
    // Same-loop carry is not a new grant and never extends the deadline.
    m_cst_rest_epoch=epoch;
    return true;
}
void CStalkerAnimationManager::cst_rest_reset(){
    m_cst_rest_replay.clear();
    m_cst_rest_name.clear();m_cst_rest_epoch=0;m_cst_rest_until=0;
    m_cst_rest_phase=csce_rest_animation::unknown_phase;m_cst_rest_phase_pending=false;
    m_cst_rest_wait_fresh=false;
    m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
    m_cst_rest_playing=false;
}
bool CStalkerAnimationManager::cst_rest_play(bool native_priority){
    if(!m_cst_rest_playing&&m_cst_rest_name.empty())return false;
    // Native callbacks are dispatched before this method. A callback which
    // completed this frame still owns the handover for this update.
    const bool native_owner=!m_script_animations.empty()||m_global_selector||
        m_global_callback||m_global_modifier||m_call_script_callback||m_call_global_callback||
        object().animation_movement_controlled();
    const bool lease_current=csce_ai_authority::valid(m_cst_rest_epoch,m_cst_rest_until,Device.dwTimeGlobal);
    const bool native_safe=object().cst_can_follow()&&!object().animation_movement_controlled();
    // Never automatically replay a released visual grant. A fresh accepted
    // host observation must clear the wait, or the original lease expires.
    if(m_cst_rest_wait_fresh){
        if(!lease_current||!m_skeleton_animated||!native_safe||native_owner||native_priority)
            cst_rest_reset();
        return false;
    }
    const bool ready=!native_priority&&!native_owner&&m_skeleton_animated&&!m_cst_rest_name.empty()&&
        csce_ai_authority::valid(m_cst_rest_epoch,m_cst_rest_until,Device.dwTimeGlobal)&&
        object().cst_can_follow()&&!object().animation_movement_controlled()&&m_script_animations.empty()&&
        !m_global_selector&&!m_global_callback&&!m_global_modifier&&
        cst_rest_motion_ready();
    if(ready){
        // A completed seated occurrence may keep its own live terminal
        // frame until the same lease expires or a fresh occurrence arrives.
        if(m_cst_rest_replay.blocked()){
            if(m_cst_rest_playing&&csce_rest_animation::seated_posture(m_cst_rest_name)&&
               cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair))return true;
            if(m_cst_rest_playing){
                global().reset();head().reset();torso().reset();legs().reset();
                m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
                m_cst_rest_playing=false;
            }
            return false;
        }
        const auto motion=m_skeleton_animated->ID_Cycle_Safe(m_cst_rest_name.c_str());
        const auto* def=motion?m_skeleton_animated->LL_GetMotionDef(motion):nullptr;
        if(cst_rest_definition(m_cst_rest_name,def)){
            bool first=!m_cst_rest_playing||m_cst_rest_pair.animation()!=motion;
            bool terminal_hold=false;
            if(!m_cst_rest_playing){
                global().reset();head().reset();torso().reset();legs().reset();
                m_cst_rest_playing=true;
            }
            // Reacquire a missing looping blend on a valid renewed grant.
            // Never restart a finite transition just because its blend ended.
            if(!first&&!cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair)){
                if(def->flags&esmStopAtEnd){
                    terminal_hold=csce_rest_animation::terminal_seated_hold(m_cst_rest_name,true,m_cst_rest_replay.blocked());
                    m_cst_rest_replay.finish();
                    if(!terminal_hold){
                        global().reset();head().reset();torso().reset();legs().reset();
                        m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
                        m_cst_rest_playing=false;
                        return false;
                    }
                    // Restore only the final visual frame, once per finite
                    // seated occurrence. Never replay a completed transition.
                }
                m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
                first=true;
            }
            m_cst_rest_pair.animation(motion);
            const bool mix=csce_rest_animation::mix_rest(first,
                csce_rest_animation::specific_rest(m_cst_rest_name),(def->flags&esmNoMix)!=0);
#ifdef USE_HEAD_BONE_PART_FAKE
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,m_script_bone_part_mask,mix);
            head().animation(assign_head_animation());
            head().play(m_skeleton_animated,head_play_callback,false,false);
#else
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,mix);
#endif
            if(!cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair)){
                const auto now=Device.dwTimeGlobal;
                if(!m_cst_rest_grant_log_at||now-m_cst_rest_grant_log_at>=8000){
                    m_cst_rest_grant_log_at=now;
                    Msg("[CSCE NPC rest receive] native=%u name=%s clip=%s result=no_playback",
                        object().ID(),object().cName().c_str(),m_cst_rest_name.c_str());
                }
                global().reset();head().reset();torso().reset();legs().reset();
                cst_rest_reset();return false;
            }
            if(first||m_cst_rest_phase_pending||terminal_hold){
                const bool once=(def->flags&esmStopAtEnd)!=0;
                for(u16 part=0;part<MAX_PARTS;++part)
                    for(u32 n=0;n<m_skeleton_animated->LL_PartBlendsCount(part);++n){
                        auto* blend=m_skeleton_animated->LL_PartBlend(part,n);
                        if(!blend||blend->motionID!=motion||blend->channel!=0||blend->Callback||
                           blend->blend_state()!=CBlend::eAccrue)continue;
                        if(terminal_hold){
                            // Only our callback-free channel-0 blends can be
                            // frozen. Native script callbacks remain untouched.
                            blend->timeCurrent=(std::max)(0.f,blend->timeTotal-SAMPLE_SPF-EPS);
                            blend->playing=false;
                            continue;
                        }
                        const auto phase=csce_rest_animation::sample_phase(blend->timeCurrent,blend->timeTotal,once);
                        if(phase==csce_rest_animation::unknown_phase)continue;
                        const float local=static_cast<float>(phase)/1000.f;
                        float next=local+csce_rest_animation::correction(local,m_cst_rest_phase,once,first);
                        if(!once){if(next<0)next+=1.f;if(next>=1)next-=1.f;}
                        const float end=(std::max)(0.f,blend->timeTotal-SAMPLE_SPF-EPS);
                        blend->timeCurrent=(std::max)(0.f,(std::min)(end,next*blend->timeTotal));
                    }
                m_cst_rest_phase_pending=false;
            }
            if(terminal_hold)
                Msg("[CSCE NPC playback] native=%u clip=%s result=terminal_seated_hold",
                    unsigned(object().ID()),m_cst_rest_name.c_str());
            // This reports the actual live renderer blend, not merely
            // receipt of the host animation name.
            const auto now=Device.dwTimeGlobal;
            if(first&&(!m_cst_rest_play_log_at||now-m_cst_rest_play_log_at>=1000)){
                m_cst_rest_play_log_at=now;
                const auto* live=cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair);
                if(live)Msg("[CSCE NPC playback] native=%u clip=%s phase=%u weight=%.3f result=active",
                    unsigned(object().ID()),m_cst_rest_name.c_str(),
                    csce_rest_animation::sample_phase(live->timeCurrent,live->timeTotal,(def->flags&esmStopAtEnd)!=0),
                    live->blendAmount);
            }
            return true;
        }
    }
    if(m_cst_rest_playing){
        const auto now=Device.dwTimeGlobal;
        if(!m_cst_rest_play_log_at||now-m_cst_rest_play_log_at>=1000){
            m_cst_rest_play_log_at=now;
            const char* reason=native_priority?"native_transition":
                !m_skeleton_animated?"missing_model":
                !csce_ai_authority::valid(m_cst_rest_epoch,m_cst_rest_until,now)?"lease_invalid":
                !object().cst_can_follow()?"native_guard":
                object().animation_movement_controlled()?"root_controller":
                !m_script_animations.empty()?"local_script_owner":
                m_global_selector?"local_global_selector":
                m_global_callback?"local_global_callback":
                m_global_modifier?"local_global_modifier":
                !cst_rest_motion_ready()?"locomotion_pending":"definition_or_clip";
            Msg("[CSCE NPC playback] native=%u clip=%s result=released reason=%s lease_time_valid=%u generation_current=%u",
                unsigned(object().ID()),m_cst_rest_name.c_str(),reason,
                unsigned(csce_ai_authority::time_valid(m_cst_rest_until,now)),
                unsigned(m_cst_rest_epoch==csce_ai_authority::current()));
        }
        // Never clear the native pairs on takeover by a script or callback.
        // The next native play_script/play_global update owns those pairs.
        if(!csce_rest_animation::native_release_preserves_pairs(native_owner,native_priority)){
            global().reset();head().reset();torso().reset();legs().reset();
        }
    }
    if(m_cst_rest_playing&&csce_rest_animation::retain_interrupted_grant(
        lease_current,m_skeleton_animated!=nullptr,native_safe,native_owner||native_priority,
        cst_rest_motion_ready())){
        // Keep the occurrence tracker, not the animation or its authority.
        // No deadline extension and no native callback or track ownership.
        m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
        m_cst_rest_playing=false;m_cst_rest_phase_pending=false;
        m_cst_rest_wait_fresh=true;
        return false;
    }
    cst_rest_reset();
    return false;
}
