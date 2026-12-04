// Visual-only playback, separate from local script queue and callbacks.
#include "cst_npc_rest_animation.hpp"
#include "cst_ai_authority.hpp"
#include "xrCore/Animation/Motion.hpp"
namespace {
bool cst_rest_definition(const std::string& name,const CMotionDef* def){
    if(!def||(def->flags&(esmFX|esmRootMover|esmNoMix)))return false;
    const bool once=(def->flags&esmStopAtEnd)!=0;
    return once?cst_rest_animation::transition_allowed(name):
        (cst_rest_animation::allowed(name)&&!cst_rest_animation::transition_allowed(name));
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
std::string CStalkerAnimationManager::cst_rest_sample(unsigned& phase) const{
    phase=cst_rest_animation::unknown_phase;
    if(!m_skeleton_animated||!object().g_Alive()||object().animation_movement_controlled())return {};
    const CStalkerAnimationPair* pair=nullptr;
    if(!m_script_animations.empty()&&!m_script_animations.front().use_movement_controller())pair=&m_script;
    else if(m_script_animations.empty())pair=&m_global;
    if(!pair)return {};
    const auto* blend=cst_live_rest_blend(*m_skeleton_animated,*pair);
    if(!blend)return {};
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
        if(!cst_rest_animation::clip_allowed(value)||
           m_skeleton_animated->ID_Cycle_Safe(name)!=motion)continue;
        const auto* def=m_skeleton_animated->LL_GetMotionDef(motion);
        if(!cst_rest_definition(value,def))continue;
        phase=cst_rest_animation::sample_phase(blend->timeCurrent,blend->timeTotal,
            (def->flags&esmStopAtEnd)!=0);
        if(cst_rest_animation::transition_allowed(value)&&phase==cst_rest_animation::unknown_phase)return {};
        return value;
    }
    return {};
}
bool CStalkerAnimationManager::cst_rest_grant(const std::string& name,unsigned phase){
    if(!m_skeleton_animated||!object().cst_can_follow()||
       !m_script_animations.empty()||m_global_selector||m_global_callback||m_global_modifier||
       !cst_rest_animation::clip_allowed(name)||!cst_rest_animation::phase_valid(phase))return false;
    const auto motion=m_skeleton_animated->ID_Cycle_Safe(name.c_str());
    if(!motion||!cst_rest_definition(name,m_skeleton_animated->LL_GetMotionDef(motion)))return false;
    if(!cst_rest_animation::stationary(std::abs(object().movement().speed())))return false;
    if(cst_rest_animation::transition_allowed(name)&&phase==cst_rest_animation::unknown_phase)return false;
    if(m_cst_rest_name!=name)
        Msg("[CST NPC activity] native id=%u clip=%s phase=%u",object().ID(),name.c_str(),phase);
    m_cst_rest_name=name;
    m_cst_rest_phase=phase;
    m_cst_rest_phase_pending=true;
    m_cst_rest_epoch=cst_ai_authority::current();
    m_cst_rest_until=Device.dwTimeGlobal+cst_ai_authority::hold_lease_ms;
    return true;
}
void CStalkerAnimationManager::cst_rest_reset(){
    m_cst_rest_name.clear();m_cst_rest_epoch=0;m_cst_rest_until=0;
    m_cst_rest_phase=cst_rest_animation::unknown_phase;m_cst_rest_phase_pending=false;
    m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
    m_cst_rest_playing=false;
}
bool CStalkerAnimationManager::cst_rest_play(){
    const bool ready=m_skeleton_animated&&!m_cst_rest_name.empty()&&
        cst_ai_authority::valid(m_cst_rest_epoch,m_cst_rest_until,Device.dwTimeGlobal)&&
        object().cst_can_follow()&&m_script_animations.empty()&&
        !m_global_selector&&!m_global_callback&&!m_global_modifier&&
        cst_rest_animation::stationary(std::abs(object().movement().speed()));
    if(ready){
        const auto motion=m_skeleton_animated->ID_Cycle_Safe(m_cst_rest_name.c_str());
        const auto* def=motion?m_skeleton_animated->LL_GetMotionDef(motion):nullptr;
        if(cst_rest_definition(m_cst_rest_name,def)){
            bool first=!m_cst_rest_playing||m_cst_rest_pair.animation()!=motion;
            if(!m_cst_rest_playing){
                global().reset();head().reset();torso().reset();legs().reset();
                m_cst_rest_playing=true;
            }
            // Reacquire a missing looping blend on a valid renewed grant.
            // Never restart a finite transition just because its blend ended.
            if(!first&&!cst_live_rest_blend(*m_skeleton_animated,m_cst_rest_pair)){
                if(def->flags&esmStopAtEnd){
                    global().reset();head().reset();torso().reset();legs().reset();
                    cst_rest_reset();return false;
                }
                m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);
                first=true;
            }
            m_cst_rest_pair.animation(motion);
#ifdef USE_HEAD_BONE_PART_FAKE
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,m_script_bone_part_mask,true);
            head().animation(assign_head_animation());
            head().play(m_skeleton_animated,head_play_callback,false,false);
#else
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,true);
#endif
            if(first||m_cst_rest_phase_pending){
                const bool once=(def->flags&esmStopAtEnd)!=0;
                for(u16 part=0;part<MAX_PARTS;++part)
                    for(u32 n=0;n<m_skeleton_animated->LL_PartBlendsCount(part);++n){
                        auto* blend=m_skeleton_animated->LL_PartBlend(part,n);
                        if(!blend||blend->motionID!=motion||blend->channel!=0||blend->Callback||
                           blend->blend_state()!=CBlend::eAccrue)continue;
                        const auto phase=cst_rest_animation::sample_phase(blend->timeCurrent,blend->timeTotal,once);
                        if(phase==cst_rest_animation::unknown_phase)continue;
                        const float local=static_cast<float>(phase)/1000.f;
                        float next=local+cst_rest_animation::correction(local,m_cst_rest_phase,once,first);
                        if(!once){if(next<0)next+=1.f;if(next>=1)next-=1.f;}
                        const float end=(std::max)(0.f,blend->timeTotal-SAMPLE_SPF-EPS);
                        blend->timeCurrent=(std::max)(0.f,(std::min)(end,next*blend->timeTotal));
                    }
                m_cst_rest_phase_pending=false;
            }
            return true;
        }
    }
    if(m_cst_rest_playing){
        global().reset();head().reset();torso().reset();legs().reset();
    }
    cst_rest_reset();
    return false;
}
