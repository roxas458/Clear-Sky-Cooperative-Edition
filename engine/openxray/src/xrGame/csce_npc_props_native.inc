// Included by attachment_owner.cpp. Presentation only: no inventory item,
// entity spawn, save entry, physics, pickup, trade or remote transform.
#include "csce_npc_props.hpp"
#include "csce_ai_authority.hpp"
#include <cmath>
#include <algorithm>
namespace {
bool cst_prop_configured(const std::string& name){
    return csce_npc_props::section_ok(name)&&pSettings&&
        pSettings->section_exist(name.c_str())&&
        pSettings->line_exist(name.c_str(),"visual")&&
        pSettings->line_exist(name.c_str(),"attach_bone_name")&&
        pSettings->line_exist(name.c_str(),"attach_angle_offset")&&
        pSettings->line_exist(name.c_str(),"attach_position_offset");
}
bool cst_prop_finite(const Fvector& v){
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);
}
}
bool CAttachmentOwner::cst_prop_permitted(const std::string& section) const{
    if(!cst_prop_configured(section))return false;
    for(const auto& allowed:m_attach_item_sections)
        if(allowed.c_str()&&section==allowed.c_str())return true;
    return false;
}
std::string CAttachmentOwner::cst_props_observe() const{
    const auto* owner=smart_cast<const CGameObject*>(this);
    if(!owner||owner->getDestroy()||!owner->Visual())return {};
    std::set<std::string> observed;
    for(const auto* attachment:attached_objects()){
        if(!attachment||!attachment->enabled())continue;
        const auto& object=attachment->object();
        if(object.H_Parent()!=owner||object.getDestroy())continue;
        const auto section=object.cNameSect();
        if(section.c_str()&&cst_prop_permitted(section.c_str()))observed.insert(section.c_str());
    }
    return csce_npc_props::encode(observed);
}
void CAttachmentOwner::cst_props_clear(){
    for(auto& row:m_cst_props)
        if(row.visual)GEnv.Render->model_Delete(row.visual);
    m_cst_props.clear();m_cst_prop_wire.clear();m_cst_prop_model=nullptr;
    m_cst_prop_epoch=0;m_cst_prop_until=0;
}
void CAttachmentOwner::cst_props_tick(){
    if(!m_cst_prop_wire.empty()&&!csce_ai_authority::time_valid(m_cst_prop_until,Device.dwTimeGlobal))
        cst_props_clear();
}
bool CAttachmentOwner::cst_props_grant(const std::string& wire){
    csce_npc_props::Sections desired;
    if(!csce_npc_props::decode(wire,desired))return false;
    auto* owner=cast_game_object();
    if(!owner||owner->getDestroy()||!owner->Visual()){cst_props_clear();return false;}
    auto* skeleton=owner->Visual()->dcast_PKinematics();
    if(!skeleton){cst_props_clear();return false;}
    if(m_cst_prop_wire!=wire||m_cst_prop_model!=owner->Visual()){
        cst_props_clear();
        m_cst_prop_wire=wire;m_cst_prop_model=owner->Visual();
        for(const auto& section:desired){
            if(!cst_prop_permitted(section))continue;
            const char* mesh=pSettings->r_string(section.c_str(),"visual");
            const char* bone=pSettings->r_string(section.c_str(),"attach_bone_name");
            if(!mesh||!*mesh||!bone||!*bone)continue;
            std::string asset(mesh);
            if(asset.size()>160||asset.find("..")!=std::string::npos||asset.find(':')!=std::string::npos||
                asset.front()=='/'||asset.front()=='\\')continue;
            if(asset.size()<4||asset.substr(asset.size()-4)!=".ogf")asset+=".ogf";
            if(!FS.exist("$game_meshes$",asset.c_str()))continue;
            const auto id=skeleton->LL_BoneID(bone);
            if(id==u16(-1)||id>=skeleton->LL_BoneCount())continue;
            const auto angle=pSettings->r_fvector3(section.c_str(),"attach_angle_offset");
            const auto offset=pSettings->r_fvector3(section.c_str(),"attach_position_offset");
            if(!cst_prop_finite(angle)||!cst_prop_finite(offset)||offset.square_magnitude()>4.f)continue;
            CstPropVisual item;
            item.section=section;item.bone=id;
            item.offset.setHPB(angle.x,angle.y,angle.z);item.offset.c=offset;
            item.visual=GEnv.Render->model_Create(asset.c_str());
            if(item.visual)m_cst_props.push_back(std::move(item));
        }
    }
    m_cst_prop_epoch=csce_ai_authority::current();
    m_cst_prop_until=Device.dwTimeGlobal+csce_ai_authority::hold_lease_ms;
    return true;
}
void CAttachmentOwner::cst_props_render(u32 context_id,IRenderable* root,const char* active){
    if(m_cst_props.empty()||!csce_ai_authority::valid(m_cst_prop_epoch,m_cst_prop_until,Device.dwTimeGlobal))return;
    auto* owner=cast_game_object();
    if(!owner||owner->getDestroy()||owner->Visual()!=m_cst_prop_model)return;
    auto* skeleton=owner->Visual()->dcast_PKinematics();
    if(!skeleton)return;
    for(auto& row:m_cst_props){
        if(!row.visual||row.bone>=skeleton->LL_BoneCount()||!skeleton->LL_GetBoneVisible(row.bone))continue;
        if(active&&row.section==active)continue;
        bool duplicate=false;
        for(const auto* item:attached_objects()){
            if(!item)continue;
            const auto section=item->object().cNameSect();
            if(section.c_str()&&row.section==section.c_str()){duplicate=true;break;}
        }
        if(duplicate)continue;
        row.transform.mul_43(skeleton->LL_GetTransform(row.bone),row.offset);
        row.transform.mulA_43(owner->XFORM());
        if(cst_prop_finite(row.transform.c))GEnv.Render->add_Visual(context_id,root,row.visual,row.transform);
    }
}
