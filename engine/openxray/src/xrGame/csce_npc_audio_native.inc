// CSoundPlayer native presentation. No remote sound path is loaded:
// the receiver can clone only a sound already registered in this NPC's catalog.
#include "csce_npc_audio.hpp"
#include "csce_ai_authority.hpp"
#include <cmath>
std::string CSoundPlayer::cst_audio_observe() const{
    csce_npc_audio::Sample sample;
    for(const auto& row:m_playing_sounds){
        if(!row.m_cst_event||!row.m_sound||!row.m_sound->_feedback()||
           !row.m_sound->_handle()||row.m_cst_event<=sample.id)continue;
        const auto elapsed=Device.dwTimeGlobal-row.m_cst_started;
        if(elapsed>csce_npc_audio::max_age||row.m_sound->_handle()->channels_num()!=1)continue;
        const char* source=row.m_sound->_handle()->file_name();
        const auto key=source?csce_npc_audio::asset_key(source):std::string{};
        if(!key.empty())sample={row.m_cst_event,elapsed,key};
    }
    return csce_npc_audio::encode(sample);
}
void CSoundPlayer::cst_audio_stop(){
    m_cst_audio_sound.stop();m_cst_audio_sound.destroy();
    m_cst_audio_epoch=0;m_cst_audio_until=0;
}
void CSoundPlayer::cst_audio_clear(){
    cst_audio_stop();m_cst_audio_events.clear();
}
bool CSoundPlayer::cst_audio_grant(unsigned host,const std::string& wire){
    csce_npc_audio::Sample sample;
    if(!csce_npc_audio::decode(wire,sample))return false;
    const auto action=m_cst_audio_events.observe(host,sample);
    using Action=csce_npc_audio::Action;
    if(action==Action::Ignore)return false;
    if(action==Action::Stop){cst_audio_stop();return true;}
    if(action==Action::Keep){
        if(m_cst_audio_sound._feedback()){
            m_cst_audio_epoch=csce_ai_authority::current();
            m_cst_audio_until=Device.dwTimeGlobal+csce_ai_authority::hold_lease_ms;
        }
        return true;
    }
    cst_audio_stop();
    if(!m_object||!DefaultSoundScene||active_sound_count(true))return false;
    const ref_sound* chosen=nullptr;
    for(const auto& collection:m_sounds){
        if(!collection.second.second)continue;
        for(const auto* sound:collection.second.second->m_sounds){
            if(!sound||!sound->_handle()||sound->_handle()->channels_num()!=1)continue;
            const auto* name=sound->_handle()->file_name();
            if(name&&csce_npc_audio::asset_key(name)==sample.asset){chosen=sound;break;}
        }
        if(chosen)break;
    }
    if(!chosen)return false;
    const float elapsed=sample.age*.001f,length=chosen->get_length_sec();
    if(!std::isfinite(length)||length<=elapsed+.05f||length>60.f)return false;
    m_cst_audio_sound.clone(*chosen,st_Effect,sg_Undefined);
    if(!m_cst_audio_sound._handle())return false;
    // No game type and no game object: the presentation must not stimulate AI.
    Fvector position=m_object->XFORM().c;position.y+=1.4f;
    m_cst_audio_sound.play_at_pos(nullptr,position);
    if(!m_cst_audio_sound._feedback()){cst_audio_stop();return false;}
    if(elapsed>0.f)m_cst_audio_sound._feedback()->set_time(elapsed);
    m_cst_audio_epoch=csce_ai_authority::current();
    m_cst_audio_until=Device.dwTimeGlobal+csce_ai_authority::hold_lease_ms;
    Msg("[CSCE NPC audio] clip=%s event=%llu age=%u",sample.asset.c_str(),
        static_cast<unsigned long long>(sample.id),sample.age);
    return true;
}
void CSoundPlayer::cst_audio_tick(){
    if(!m_cst_audio_sound._handle())return;
    if(!m_object||!m_cst_audio_sound._feedback()||active_sound_count(true)||
       !csce_ai_authority::valid(m_cst_audio_epoch,m_cst_audio_until,Device.dwTimeGlobal)){
        cst_audio_stop();return;
    }
    Fvector position=m_object->XFORM().c;position.y+=1.4f;
    m_cst_audio_sound._feedback()->set_position(position);
}
