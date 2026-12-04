// Visual-only playback, separate from local script queue and callbacks.
#include "cst_npc_rest_animation.hpp"
#include "cst_ai_authority.hpp"
#include "xrCore/Animation/Motion.hpp"
std::string CStalkerAnimationManager::cst_rest_sample() const{
    if(!m_skeleton_animated||!object().g_Alive()||object().animation_movement_controlled())return {};
    const CStalkerAnimationPair* pair=nullptr;
    if(!m_script_animations.empty()&&m_script.blend()&&m_script.animation()&&
       !m_script_animations.front().use_movement_controller())pair=&m_script;
    else if(m_global.blend()&&m_global.animation())pair=&m_global;
    if(!pair)return {};
    const auto motion=pair->animation();
    const auto* def=m_skeleton_animated->LL_GetMotionDef(motion);
    if(!def||(def->flags&(esmFX|esmStopAtEnd|esmRootMover)))return {};
    const auto* name=m_skeleton_animated->LL_MotionDefName_dbg(motion).first;
    if(!name)return {};
    std::string value(name);
    return cst_rest_animation::allowed(value)?value:std::string{};
}
bool CStalkerAnimationManager::cst_rest_grant(const std::string& name){
    if(!m_skeleton_animated||!object().cst_can_follow()||
       !m_script_animations.empty()||m_global_selector||m_global_callback||m_global_modifier||
       !cst_rest_animation::allowed(name))return false;
    const auto motion=m_skeleton_animated->ID_Cycle_Safe(name.c_str());
    if(!motion)return false;
    const auto* def=m_skeleton_animated->LL_GetMotionDef(motion);
    if(!def||(def->flags&(esmFX|esmStopAtEnd|esmRootMover)))return false;
    if(!cst_rest_animation::stationary(std::abs(object().movement().speed())))return false;
    m_cst_rest_name=name;
    m_cst_rest_epoch=cst_ai_authority::current();
    m_cst_rest_until=Device.dwTimeGlobal+cst_ai_authority::hold_lease_ms;
    return true;
}
void CStalkerAnimationManager::cst_rest_reset(){
    m_cst_rest_name.clear();m_cst_rest_epoch=0;m_cst_rest_until=0;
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
        if(def&&!(def->flags&(esmFX|esmStopAtEnd|esmRootMover))){
            if(!m_cst_rest_playing){
                global().reset();head().reset();torso().reset();legs().reset();
                m_cst_rest_playing=true;
            }
            m_cst_rest_pair.animation(motion);
#ifdef USE_HEAD_BONE_PART_FAKE
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,m_script_bone_part_mask,true);
            head().animation(assign_head_animation());
            head().play(m_skeleton_animated,head_play_callback,false,false);
#else
            m_cst_rest_pair.play(m_skeleton_animated,nullptr,false,false,false,true);
#endif
            return true;
        }
    }
    if(m_cst_rest_playing){
        global().reset();head().reset();torso().reset();legs().reset();
    }
    cst_rest_reset();
    return false;
}
