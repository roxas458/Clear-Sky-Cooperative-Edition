// Included in the Windows xrGame frame integration after engine headers.
#include "csce_player_equipment.hpp"
#include "csce_held_transform.hpp"
#include "Inventory.h"
#include "inventory_item.h"
#include "HudItem.h"
#include "Torch.h"
#include "xrServerEntities/clsid_game.h"
#include "xrCore/Animation/SkeletonMotions.hpp"
#include "Include/xrRender/animation_blend.h"
#include "csce_native_player_lifetime.hpp"
#include "csce_engine_opt.hpp"
#include "csce_remote_frame_budget.hpp"
#include "csce_player_animation.hpp"
#include "csce_animation_recovery.hpp"
// A remote participant must never be spawned as the single-player CActor.
// This factory accepts a locally reserved engine ID, not a peer's native ID.
// Resolve the attachment only from the receiving game's local LTX data.
// No native inventory entity is created, and no asset path is received.
namespace csce_attachment {
inline bool configured(const std::string& section){
    return section!="-"&&csce_equipment::valid_section(section)&&pSettings&&
        pSettings->section_exist(section.c_str())&&
        pSettings->line_exist(section.c_str(),"visual")&&
        pSettings->line_exist(section.c_str(),"attach_bone_name")&&
        pSettings->line_exist(section.c_str(),"attach_angle_offset")&&
        pSettings->line_exist(section.c_str(),"attach_position_offset");
}
// Observe only the selected visible HUD item, not its gameplay actions.
inline std::string held(const CActor& actor){
    if(!actor.g_Alive())return "-";
    auto* active=actor.inventory().ActiveItem();
    if(!active)return "-";
    auto& object=active->object();
    const auto* hud=smart_cast<CHudItem*>(active);
    if(!hud||hud->IsHidden()||object.getDestroy()||object.H_Parent()!=&actor)return "-";
    const auto section=object.cNameSect();
    if(!section.c_str()||!csce_equipment::valid_held(section.c_str()))return "-";
    return section.c_str();
}
inline bool torch_on(const CActor& actor){
    if(!actor.g_Alive())return false;
    const auto* torch=smart_cast<CTorch*>(actor.inventory().ItemFromSlot(TORCH_SLOT));
    return torch&&torch->H_Parent()==&actor&&!torch->getDestroy()&&torch->torch_active();
}
inline std::string observe(const CActor& actor){
    if(!actor.g_Alive())return "-";
    std::set<std::string> chosen;
    csce_equipment::Attachments ordered;
    // The torch is equipped in its own slot, independently of whether
    // the native attachment list includes it or its light is switched on.
    if(const auto* torch=smart_cast<CTorch*>(actor.inventory().ItemFromSlot(TORCH_SLOT))){
        if(torch->H_Parent()==&actor&&!torch->getDestroy()){
            const auto section=torch->cNameSect();
            if(section.c_str()&&configured(section.c_str())){
                ordered.emplace_back(section.c_str());
                chosen.insert(section.c_str());
            }
        }
    }
    for(const auto* attachment:actor.attached_objects()){
        if(!attachment||!attachment->enabled())continue;
        const auto& item=attachment->object();
        if(item.H_Parent()!=&actor||item.getDestroy())continue;
        const auto section=item.cNameSect();
        if(!section.c_str()||!configured(section.c_str()))continue;
        if(chosen.insert(section.c_str()).second)
            ordered.emplace_back(section.c_str());
    }
    return csce_equipment::attachment_list(ordered);
}
}
class CstRemotePlayerObject final : public CGameObject {
    bool spatial_registered_=false;
    bool initialized_=false;
    bool adopted_=false;
    csce_native_player::Identity peer_identity_;
    csce_native_player::MotionFilter motion_filter_;
    csce_remote_perf::WireCache<csce_equipment::Presentation> appearance_cache_;
    csce_engine_opt::Timings pose_perf_,bone_perf_;
    uint64_t appearance_hits_=0,attachment_layout_changes_=0,bone_forced_=0,bone_native_=0,bone_exact_=0;
    std::chrono::steady_clock::time_point next_perf_log_{};
    void report_pose_perf(std::chrono::steady_clock::time_point started){
        const auto now=std::chrono::steady_clock::now();
        pose_perf_.record(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(now-started).count()));
        if(next_perf_log_==std::chrono::steady_clock::time_point{}){
            next_perf_log_=now+std::chrono::seconds(5);return;
        }
        if(now<next_perf_log_)return;
        Msg("[CSCE perf remote] peer=%u calls=%llu pose_mean_us=%llu pose_peak_us=%llu bones_mean_us=%llu bones_peak_us=%llu cache_hits=%llu layout_changes=%llu bone_forced=%llu bone_native=%llu bone_exact=%llu",
            peer_identity_.peer().connection,
            (unsigned long long)pose_perf_.calls,(unsigned long long)pose_perf_.mean(),
            (unsigned long long)pose_perf_.peak_us,(unsigned long long)bone_perf_.mean(),
            (unsigned long long)bone_perf_.peak_us,(unsigned long long)appearance_hits_,
            (unsigned long long)attachment_layout_changes_,(unsigned long long)bone_forced_,
            (unsigned long long)bone_native_,(unsigned long long)bone_exact_);
        next_perf_log_=now+std::chrono::seconds(5);
        pose_perf_={};bone_perf_={};
        appearance_hits_=attachment_layout_changes_=bone_forced_=bone_native_=bone_exact_=0;
    }
    csce_native_player::Fresh interaction_fresh_;
    std::string peer_name_,peer_faction_;
    std::string torso_section_;
    unsigned torso_slot_=0,torso_motion_=~0u;
    MotionID torso_cycle_;
    bool full_body_phase_=false;
    csce_player_anim::Movement movement_;
    csce_player_anim::Cycle previous_cycle_=csce_player_anim::Cycle::idle;
    csce_player_anim::Stride previous_stride_=csce_player_anim::Stride::forward;
    csce_animation_recovery::LoopCheck loop_check_;
    static bool lost_loop(IKinematicsAnimated& anim,MotionID cycle){
        if(!cycle.valid())return false;
        auto* def=anim.LL_GetMotionDef(cycle);
        if(!def)return false;
        return csce_animation_recovery::missing_loop(def->StopAtEnd(),def->bone_or_part,
            u16(-1),MAX_PARTS,[&](unsigned part){
                for(u32 n=0;n<anim.LL_PartBlendsCount(part);++n){
                    const auto* blend=anim.LL_PartBlend(part,n);
                    if(blend&&blend->channel==0&&blend->motionID==cycle&&
                       blend->blend_state()==CBlend::eAccrue&&blend->playing)return true;
                }
                return false;
            });
    }
    MotionID locomotion_cycle_;
    bool pose_cycle_initialized_=false,cycle_started_=false;
    unsigned cycle_reported_=0;
    csce_animation_recovery::Retry locomotion_retry_,torso_retry_;
    Fbox fallback_box_{};
    CCF_Shape* body_query_=nullptr;
    unsigned body_stance_=~0u;
    unsigned body_motion_=0;
    csce_equipment::ActorState actor_state_{};
    struct AttachmentVisual {
        IRenderVisual* visual=nullptr;
        u16 bone=u16(-1);
        u16 trace_bone=u16(-1);
        int trace_visible=-1;
        Fmatrix offset{},transform{};
        bool ready=false;
    };
    std::map<std::string,AttachmentVisual> attachments_;
    AttachmentVisual held_;
    u16 held_guide_=u16(-1);
    std::string held_section_="-";
    ref_light torch_light_,torch_fill_;
    bool torch_on_=false,torch_reported_=false;
    void clear_torch(){
        if(torch_light_){
            torch_light_->set_active(false);
            torch_light_.destroy();
        }
        if(torch_fill_){
            torch_fill_->set_active(false);
            torch_fill_.destroy();
        }
        if(torch_reported_)Msg("[CSCE remote torch] local=%u off",unsigned(ID()));
        torch_on_=false;torch_reported_=false;
    }
    void update_torch(){
        if(!torch_on_){clear_torch();return;}
        if(!adopted_||getDestroy()||!GEnv.Render)return;
        if(!torch_light_){
            torch_light_=GEnv.Render->light_create();
            if(torch_light_){
                // Local visual only; no remote lighting parameters.
                torch_light_->set_type(IRender_Light::SPOT);
                torch_light_->set_shadow(false);
                Fcolor color;color.set(.9f,.88f,.75f,1.f);
                torch_light_->set_color(color);
                torch_light_->set_range(18.f);
                torch_light_->set_cone(deg2rad(45.f));
            }
        }
        // Native CTorch also uses a close-range omni light. Keep it
        // independently allocated so a failed spot does not suppress fill.
        if(!torch_fill_){
            torch_fill_=GEnv.Render->light_create();
            if(torch_fill_){
                torch_fill_->set_type(IRender_Light::POINT);
                torch_fill_->set_shadow(false);
                Fcolor fill;fill.set(.26f,.24f,.19f,1.f);
                torch_fill_->set_color(fill);
                torch_fill_->set_range(3.f);
            }
        }
        Fvector position=Position();
        position.y+=body_motion_==4?.95f:1.5f;
        Fvector dir=XFORM().k,right=XFORM().i;
        const auto& look=actor_state_.look;
        if(look.present&&csce_equipment::valid_look(look)){
            constexpr float rad=.00174532925199f;
            const float yaw=float(look.yaw)*rad;
            const float pitch=(float(look.pitch)-900.f)*rad;
            const float cp=std::cos(pitch);
            dir.set(std::sin(yaw)*cp,std::sin(pitch),std::cos(yaw)*cp);
            right.set(std::cos(yaw),0.f,-std::sin(yaw));
        }
        // Shift the approximate emitter slightly in front of the avatar.
        position.mad(dir,.2f);
        if(torch_light_){
            torch_light_->set_position(position);
            torch_light_->set_rotation(dir,right);
            torch_light_->set_active(true);
        }
        if(torch_fill_){
            torch_fill_->set_position(position);
            torch_fill_->set_active(true);
        }
        if(!torch_reported_){
            Msg("[CSCE remote torch] local=%u on spot=%u fill=%u pos=%.2f,%.2f,%.2f dir=%.2f,%.2f,%.2f",
                unsigned(ID()),torch_light_&&torch_light_->get_active()?1u:0u,
                torch_fill_&&torch_fill_->get_active()?1u:0u,position.x,position.y,position.z,dir.x,dir.y,dir.z);
            torch_reported_=true;
        }
    }
    void clear_held(){
        release_attachment(held_);
        held_.offset.identity();
        held_section_="-";
        held_guide_=u16(-1);
    }
    void update_torso(IKinematicsAnimated& anim,const std::string& section,unsigned motion,double seconds){
        if(full_body_phase_){
            torso_motion_=~0u;
            torso_cycle_.invalidate();torso_retry_.clear();
            return;
        }
        const bool changed=section!=torso_section_;
        if(!changed&&motion==torso_motion_&&!torso_retry_.due(seconds))return;
        const bool recovering=torso_retry_.pending();
        if(changed){
            torso_section_=section;
            torso_slot_=0;
            if(section!="-"&&pSettings&&pSettings->section_exist(section.c_str()))
                pSettings->read_if_exists(torso_slot_,section.c_str(),"animation_slot");
        }
        torso_motion_=motion;
        const auto neutral_name=csce_equipment::torso_cycle(0,motion);
        auto neutral=anim.ID_Cycle_Safe(neutral_name.c_str());
        if(!neutral.valid())neutral=anim.ID_Cycle_Safe(motion==4?"cr_torso_0_idle_0":"norm_torso_0_idle_0");
        if(!neutral.valid()&&motion==4)neutral=anim.ID_Cycle_Safe("norm_torso_0_aim_0");
        const auto* neutral_def=neutral.valid()?anim.LL_GetMotionDef(neutral):nullptr;
        const auto part=neutral_def?neutral_def->bone_or_part:anim.LL_PartID("torso");
        if(part>=MAX_PARTS){
            if(changed||!recovering)Msg("[CSCE torso] local=%u section=%s result=no_torso_partition",unsigned(ID()),section.c_str());
            torso_retry_.result(seconds,false);
            return;
        }
        auto cycle=anim.ID_Cycle_Safe(csce_equipment::torso_cycle(torso_slot_,motion).c_str());
        const auto* def=cycle.valid()?anim.LL_GetMotionDef(cycle):nullptr;
        if(!def||def->bone_or_part!=part)cycle=neutral;
        bool played=cycle.valid()&&cycle==torso_cycle_;
        if(cycle.valid()&&!played&&anim.PlayCycle(cycle,TRUE)){torso_cycle_=cycle;played=true;}
        torso_retry_.result(seconds,played);
        if(changed||(recovering&&played)||(!recovering&&!played))Msg("[CSCE torso] local=%u section=%s slot=%u part=%u result=%s",
            unsigned(ID()),section.c_str(),torso_slot_,unsigned(part),
            !cycle.valid()||cycle!=torso_cycle_?"unavailable":cycle==neutral?"neutral":"equipped");
    }
    static u16 actor_bone(IKinematics& skeleton,const char* key){
        if(!pSettings->section_exist("actor")||!pSettings->line_exist("actor",key))return u16(-1);
        const auto* name=pSettings->r_string("actor",key);
        return name&&*name?skeleton.LL_BoneID(name):u16(-1);
    }
    void update_held(const std::string& section){
        auto* skeleton=Visual()?Visual()->dcast_PKinematics():nullptr;
        if(!skeleton||section=="-"){
            if(held_section_!="-"||held_.visual)clear_held();
            return;
        }
        if(section!=held_section_){
            clear_held();held_section_=section;
            // Accept only an installed item section and local world mesh.
            // No asset path comes from the peer; no inventory object is spawned.
            if(!csce_equipment::valid_held(section)||!pSettings||
               !pSettings->section_exist(section.c_str())||
               !pSettings->line_exist(section.c_str(),"visual"))return;
            const auto* mesh=pSettings->r_string(section.c_str(),"visual");
            if(!mesh||!*mesh||!FS.exist("$game_meshes$",mesh))return;
            held_.bone=actor_bone(*skeleton,"weapon_bone0");
            if(held_.bone==u16(-1))held_.bone=skeleton->LL_BoneID("bip01_r_hand");
            if(held_.bone==u16(-1))return;
            const auto* local=section.c_str();
            if(pSettings->line_exist(local,"hand_dependence")){
                const auto one_hand=pSettings->r_s32(local,"hand_dependence")==hd1Hand;
                held_guide_=actor_bone(*skeleton,one_hand?"weapon_bone2":"weapon_bone1");
                if(pSettings->line_exist(local,"position")&&pSettings->line_exist(local,"orientation")){
                    const auto pos=pSettings->r_fvector3(local,"position");
                    const auto rot=pSettings->r_fvector3(local,"orientation");
                    if(csce_equipment::finite_vector(pos)&&csce_equipment::finite_vector(rot)){
                        held_.offset.setHPB(deg2rad(rot.x),deg2rad(rot.y),deg2rad(rot.z));
                        held_.offset.translate_over(pos);
                    }
                }
            }
            held_.visual=GEnv.Render->model_Create(mesh);
            Msg("[CSCE held visual] peer=%u section=%s loaded=%u guide=%d",ID(),section.c_str(),held_.visual?1u:0u,
                held_guide_==u16(-1)?-1:int(held_guide_));
        }
        held_.ready=false;
        if(!held_.visual||held_.bone==u16(-1))return;
        const auto& hand=skeleton->LL_GetTransform(held_.bone);
        const auto* guide=held_guide_==u16(-1)?nullptr:&skeleton->LL_GetTransform(held_guide_);
        csce_equipment::held_transform(held_.transform,hand,guide,XFORM(),held_.offset);
        held_.ready=true;
    }
    static void release_attachment(AttachmentVisual& item){
        if(item.visual)GEnv.Render->model_Delete(item.visual);
        item.visual=nullptr;item.ready=false;item.bone=u16(-1);
    }
    void clear_attachment(){
        for(auto& row:attachments_)release_attachment(row.second);
        attachments_.clear();clear_held();
    }
    void update_attachment(const csce_equipment::Attachments& desired,bool torch_on){
        auto* skeleton=Visual()?Visual()->dcast_PKinematics():nullptr;
        if(!skeleton){clear_attachment();return;}
        if(!csce_remote_perf::same_keys(desired,attachments_)){
            ++attachment_layout_changes_;
            for(auto it=attachments_.begin();it!=attachments_.end();){
                if(std::find(desired.begin(),desired.end(),it->first)==desired.end()){
                    release_attachment(it->second);it=attachments_.erase(it);
                }else ++it;
            }
        for(const auto& name:desired){
            if(attachments_.count(name))continue;
            // Keep a failed entry until the equipment changes, avoiding
            // repeated allocation attempts every frame.
            auto& item=attachments_[name];
            if(!csce_attachment::configured(name)){
                Msg("[CSCE attachment visual] local=%u section=%s result=config_missing",unsigned(ID()),name.c_str());
                continue;
            }
            const auto* section=name.c_str();
            const auto* mesh=pSettings->r_string(section,"visual");
            const auto* bone=pSettings->r_string(section,"attach_bone_name");
            if(!mesh||!*mesh||!bone||!*bone)continue;
            item.bone=skeleton->LL_BoneID(bone);
            const auto angle=pSettings->r_fvector3(section,"attach_angle_offset");
            const auto offset=pSettings->r_fvector3(section,"attach_position_offset");
            if(item.bone==u16(-1)||!std::isfinite(angle.x)||!std::isfinite(angle.y)||
               !std::isfinite(angle.z)||!std::isfinite(offset.x)||!std::isfinite(offset.y)||
               !std::isfinite(offset.z)||!FS.exist("$game_meshes$",mesh)){
                Msg("[CSCE attachment visual] local=%u section=%s bone=%s mesh=%s result=invalid_attachment",
                    unsigned(ID()),name.c_str(),bone,mesh);
                continue;
            }
            item.offset.setHPB(angle.x,angle.y,angle.z);
            item.offset.c=offset;
            item.visual=GEnv.Render->model_Create(mesh);
            if(item.visual&&pSettings->line_exist(section,"class")&&
               pSettings->r_clsid(section,"class")==CLSID_DEVICE_TORCH&&pSettings->line_exist(section,"light_trace_bone")){
                if(auto* model=item.visual->dcast_PKinematics()){
                    const auto trace=model->LL_BoneID(pSettings->r_string(section,"light_trace_bone"));
                    if(trace!=model->LL_GetBoneRoot())item.trace_bone=trace;
                }
            }
            Msg("[CSCE attachment visual] local=%u section=%s bone=%s mesh=%s loaded=%u trace_bone=%d",
                unsigned(ID()),name.c_str(),bone,mesh,item.visual?1u:0u,
                item.trace_bone==u16(-1)?-1:int(item.trace_bone));
        }
        }
        // Keep per-frame bone transforms and torch visibility, even when
        // the attachment roster itself did not change.
        for(auto& row:attachments_){
            auto& item=row.second;item.ready=false;
            if(!item.visual||item.bone==u16(-1))continue;
            if(item.trace_bone!=u16(-1))
                csce_equipment::update_torch_trace(*item.visual->dcast_PKinematics(),
                    item.trace_bone,item.trace_visible,torch_on);
            item.transform.mul_43(skeleton->LL_GetTransform(item.bone),item.offset);
            item.transform.mulA_43(XFORM());item.ready=true;
        }
    }
    CLevel* reservation_level_=nullptr;
    xrServer* reservation_server_=nullptr;
    u16 reservation_id_=u16(-1);
    u64 reservation_ticket_=0;
    void remove_recognition(){
        csce_native_player::recognition.remove(reservation_id_,reservation_ticket_);
    }
    void publish_recognition(){
        if(!adopted_||!reservation_level_||!reservation_ticket_||!interaction_fresh_.current()){
            remove_recognition();return;
        }
        csce_native_player::Presence row;
        row.peer=peer_identity_.peer();
        row.handle={ID(),reinterpret_cast<std::uintptr_t>(static_cast<IGameObject*>(this)),reservation_ticket_};
        row.scope=reinterpret_cast<std::uintptr_t>(reservation_level_);
        row.transform=motion_filter_.current();
        row.motion=body_motion_;
        row.name=peer_name_;row.faction=peer_faction_;
        csce_native_player::recognition.publish(std::move(row));
    }
public:
    ~CstRemotePlayerObject() override {
        remove_recognition();
        clear_torch();clear_attachment();
        xr_delete(body_query_);
        // CObjectList::Destroy unregisters before deleting the instance.
        if(reservation_ticket_&&reservation_level_&&reservation_server_&&
           g_pGameLevel==reservation_level_&&reservation_level_->Server==reservation_server_&&
           !reservation_level_->Objects.net_Find(reservation_id_))
            reservation_server_->CstReleasePeerId(reservation_id_,reservation_ticket_);
    }
    void own_reservation(CLevel& level,u16 id,u64 ticket){
        reservation_level_=&level;reservation_server_=level.Server;
        reservation_id_=id;reservation_ticket_=ticket;
    }
    u64 reservation_ticket()const{return reservation_ticket_;}
    bool matches_peer(const csce_native_player::Peer& peer)const{return peer_identity_.matches(peer);}
    bool publish(CLevel& level){
        if(!initialized_||adopted_||getDestroy()||
           level.Objects.net_Find(ID())!=static_cast<IGameObject*>(this)||
           !owns_reservation(level,reservation_ticket_))return false;
        adopted_=true;
        Center(spatial.sphere.P);spatial.sphere.R=Radius();
        setVisible(true);
        SpatialBase::spatial_register();spatial_registered_=true;
        update_torch();
        publish_recognition();
        return true;
    }
    bool owns_reservation(const CLevel& level,u64 expected)const{
        return expected&&reservation_server_&&reservation_ticket_==expected&&reservation_level_==&level&&level.Server==reservation_server_&&
            reservation_server_->CstOwnsPeerId(reservation_id_,reservation_ticket_);
    }
    bool net_Relevant() override {return false;}
    bool net_SaveRelevant() override {return false;}
    bool UsedAI_Locations() override {return false;}
    bool register_schedule() const override {return false;}
    bool use(IGameObject*) override {return false;}
    bool net_Spawn(CSE_Abstract*) override {return false;}
    void net_Relcase(IGameObject*) override {}
    void OnEvent(NET_Packet&,u16) override {}
    void UpdateCL() override {}
    void Center(Fvector& c)const override {
        c=Position();
        if(Visual())XFORM().transform_tiny(c,Visual()->getVisData().sphere.P);
    }
    float Radius()const override {
        return Visual()?Visual()->getVisData().sphere.R:.5f;
    }
    const Fbox& BoundingBox()const override {
        return Visual()?Visual()->getVisData().box:fallback_box_;
    }
    void renderable_Render(u32 context,IRenderable* root) override {
        if(Visual()&&getVisible()&&!getDestroy()){
            GEnv.Render->add_Visual(context,root,Visual(),XFORM());
            if(held_.ready&&held_.visual)GEnv.Render->add_Visual(context,root,held_.visual,held_.transform);
            // OpenXRay IRender_interface::add_Visual takes Fmatrix&.
            for(auto& row:attachments_){
                auto& item=row.second;
                if(row.first!=held_section_&&item.ready&&item.visual)GEnv.Render->add_Visual(context,root,item.visual,item.transform);
            }
        }
    }
    bool prepare(u16 id,const char* name,const std::string& model,const csce_native_player::Peer& peer){
        if(initialized_||id==u16(-1)||!name||!*name||
           model.empty()||!FS.exist("$game_meshes$",model.c_str())||!peer_identity_.bind(peer))return false;
        // The local configured player mesh is the only permitted asset source.
        auto* visual=GEnv.Render->model_Create(model.c_str());
        if(!visual)return false;
        if(!visual->dcast_PKinematicsAnimated()){
            GEnv.Render->model_Delete(visual);return false;
        }
        if(!CstInitRemoteIdentity(id,name,model.c_str(),visual)){
            GEnv.Render->model_Delete(visual);return false;
        }
        initialized_=true;
        fallback_box_.vMin.set(-.35f,0.f,-.35f);
        fallback_box_.vMax.set(.35f,1.8f,.35f);
        return true;
    }
    // A native collision form used only for peer body queries. Never expose
    // this client-only object to ordinary server-owned collision events.
    void update_body(unsigned motion){
        const unsigned stance=motion==4?1u:0u;
        if(!body_query_||stance!=body_stance_){
            xr_delete(body_query_);
            body_query_=xr_new<CCF_Shape>(this);
            const float height=stance?1.15f:1.75f;
            constexpr float radius=.30f;
            const unsigned count=stance?3u:5u;
            for(unsigned i=0;i<count;++i){
                Fsphere sphere;
                Fvector center;center.set(0.f,radius+(height-2.f*radius)*float(i)/float(count-1),0.f);
                sphere.set(center,radius);
                body_query_->add_sphere(sphere);
            }
            body_query_->ComputeBounds();
            body_stance_=stance;
        }
        body_motion_=motion;
    }
    const csce_equipment::ActorState& observed_actor_state()const{return actor_state_;}
    bool interaction_identity(const csce_native_player::Peer& peer,std::string& name,std::string& faction)const{
        if(!matches_peer(peer)||!adopted_||!initialized_||!getVisible()||getDestroy()||
           !interaction_fresh_.current()||peer_name_.empty())return false;
        name=peer_name_;faction=peer_faction_;return true;
    }
    void retire_presentation(){
        clear_torch();remove_recognition();interaction_fresh_.clear();setVisible(false);
    }
    bool body_pose(Fvector& feet,unsigned& motion)const{
        if(!initialized_||!adopted_||!body_query_||!getVisible()||getDestroy()||!interaction_fresh_.current())return false;
        feet=Position();motion=body_motion_;return true;
    }
    bool body_pick(const Fvector& eye,const Fvector& direction,float limit,float& hit){
        Fvector feet;unsigned motion;
        if(!body_pose(feet,motion)||!std::isfinite(limit)||limit<=0.f)return false;
        collide::ray_defs ray(eye,direction,limit,CDB::OPT_ONLYNEAREST,collide::rqtShape);
        collide::rq_results results;
        if(!body_query_->_RayQuery(ray,results))return false;
        bool found=false;float nearest=limit;
        for(const auto& row:results.r_results()){
            if(row.O==static_cast<IGameObject*>(this)&&std::isfinite(row.range)&&row.range>=0.f&&row.range<nearest){
                nearest=row.range;found=true;
            }
        }
        if(found)hit=nearest;
        return found;
    }
    template<class Pose>
    bool apply_pose(const Pose& p){
        const auto pose_started=std::chrono::steady_clock::now();
        bool reused=false;
        const auto* cached=appearance_cache_.read(p.appearance,csce_equipment::parse_presentation,reused);
        if(!cached)return false;
        if(reused)++appearance_hits_;
        const auto& observed=*cached;
        const auto grounding=observed.actor.grounding;
        if(!p.alive||!initialized_||getDestroy()||!Visual()||!matches_peer({p.id,p.binding,p.incarnation})||
           !motion_filter_.accept_buffered({p.x,p.y,p.z,p.yaw},pose_started))return false;
        auto* anim=Visual()->dcast_PKinematicsAnimated();
        if(!anim)return false;
        // Use the same buffered transform that is rendered by the native object.
        // Animation selection is visual only: it never changes the network pose.
        using namespace csce_player_anim;
        const double seconds=std::chrono::duration<double>(pose_started.time_since_epoch()).count();
        const auto gait=movement_.update(p.motion,p.x,p.z,seconds,p.yaw);
        const auto desired=select(gait,static_cast<unsigned>(grounding),p.motion);
        const auto direction=leg_direction(desired,movement_.direction());
        if(loop_check_.due(seconds)){
            if(cycle_started_&&lost_loop(*anim,locomotion_cycle_))cycle_started_=false;
            if(!full_body_phase_&&lost_loop(*anim,torso_cycle_)){
                torso_cycle_.invalidate();torso_motion_=~0u;
            }
        }
        const bool transition=!pose_cycle_initialized_||desired!=previous_cycle_||
            direction!=previous_stride_||(!cycle_started_&&!locomotion_retry_.pending())||
            locomotion_retry_.due(seconds);
        bool legs_changed=false;
        if(transition){
            const bool was_full_body=full_body_phase_;
            const auto preferred=candidates(desired,direction);
            const char* used=nullptr;
            bool failed_start=false;
            const bool recovering=locomotion_retry_.pending();
            auto play=[&](const char* name){
                if(!name)return false;
                const auto cycle=anim->ID_Cycle_Safe(name);
                if(!cycle.valid())return false;
                const auto* def=anim->LL_GetMotionDef(cycle);
                if(!def)return false;
                const bool all=def->bone_or_part==u16(-1);
                if(!all&&def->bone_or_part>=MAX_PARTS)return false;
                // Adjacent states can resolve to the same asset. Preserve its
                // phase rather than blending it back to the first frame.
                if(!cycle_started_||cycle!=locomotion_cycle_){
                    const BOOL mix=cycle_started_?TRUE:FALSE;
                    const bool started=all?csce_animation_recovery::play_parts(MAX_PARTS,[&](unsigned part){
                        return anim->LL_PlayCycle(static_cast<u16>(part),cycle,mix,nullptr,nullptr)!=nullptr;
                    }):anim->PlayCycle(cycle,mix)!=nullptr;
                    if(!started){failed_start=true;return false;}
                    locomotion_cycle_=cycle;cycle_started_=true;legs_changed=true;
                }
                full_body_phase_=all;used=name;
                return true;
            };
            auto try_names=[&](const Names& names){
                for(const auto* name:names)if(play(name))return true;
                return false;
            };
            bool played=try_names(preferred);
            const auto ground_cycle=select(gait,0,p.motion);
            if(!played&&ground_cycle!=desired)played=try_names(candidates(ground_cycle,movement_.direction()));
            if(!played&&desired!=Cycle::idle)played=try_names(candidates(Cycle::idle));
            const unsigned bit=1u<<static_cast<unsigned>(desired);
            const bool retry_needed=!played||failed_start;
            locomotion_retry_.result(seconds,!retry_needed);
            if(!(cycle_reported_&bit)||(recovering&&!retry_needed)){
                cycle_reported_|=bit;
                Msg("[CSCE player animation] local=%u requested=%s selected=%s full_body=%u retry=%u",
                    unsigned(ID()),preferred[0],used?used:"unavailable",unsigned(full_body_phase_),unsigned(retry_needed));
            }
            // An unsupported cycle on an already visible model must not
            // retire and recreate the remote object every frame.
            if(!played&&!pose_cycle_initialized_)return false;
            if(played&&!full_body_phase_&&(was_full_body||!pose_cycle_initialized_)){
                const auto head=anim->ID_Cycle_Safe("head_idle_0");
                const auto* def=head.valid()?anim->LL_GetMotionDef(head):nullptr;
                if(def&&def->bone_or_part<MAX_PARTS)anim->PlayCycle(head,TRUE);
            }
            previous_cycle_=desired;previous_stride_=direction;pose_cycle_initialized_=true;
        }
        const unsigned visual_motion=gait==Gait::crouch_idle||gait==Gait::crouch_walk?4u:
            gait==Gait::sprint?3u:gait==Gait::run?2u:gait==Gait::walk?1u:0u;
        const auto old_torso=torso_cycle_;
        update_torso(*anim,p.alive?observed.held:"-",visual_motion,seconds);
        anim->UpdateTracks();
        if(auto* bones=Visual()->dcast_PKinematics()){
            csce_engine_opt::Measure measure(bone_perf_);
            using csce_remote_perf::BoneUpdate;
            const auto update=csce_remote_perf::bone_update(legs_changed,old_torso!=torso_cycle_,
                !observed.attachments.empty(),observed.held!="-");
            if(update==BoneUpdate::invalidate)++bone_forced_;
            else if(update==BoneUpdate::exact)++bone_exact_;
            else ++bone_native_;
            csce_remote_perf::refresh(*bones,update);
        }
        // Render, attachments and native body queries all use this exact
        // transform; do not smooth the collision shape independently.
        const auto& pose=motion_filter_.current();
        XFORM().rotateY(pose.yaw);Position().set(pose.x,pose.y,pose.z);
        update_body(p.motion);
        actor_state_=observed.actor;
        peer_name_=p.name;peer_faction_=p.faction;
        if(p.alive)interaction_fresh_.observe();else interaction_fresh_.clear();
        if(p.alive){
            update_attachment(observed.attachments,observed.torch_on);
            update_held(observed.held);
        }else clear_attachment();
        torch_on_=p.alive&&observed.torch_on;
        // A prepared object is not yet a registered world participant.
        // Publication occurs only after successful object-list adoption.
        if(adopted_){
            update_torch();
            Center(spatial.sphere.P);spatial.sphere.R=Radius();
            setVisible(true);
            if(spatial_registered_)SpatialBase::spatial_move();
            publish_recognition();
        }
        report_pose_perf(pose_started);
        return true;
    }
    void net_Destroy() override {
        appearance_cache_.clear();
        loop_check_.clear();previous_stride_=csce_player_anim::Stride::forward;
        movement_.clear();pose_cycle_initialized_=false;cycle_started_=false;
        locomotion_cycle_.invalidate();full_body_phase_=false;cycle_reported_=0;
        locomotion_retry_.clear();torso_retry_.clear();
        previous_cycle_=csce_player_anim::Cycle::idle;
        torso_motion_=~0u;torso_cycle_.invalidate();
        pose_perf_={};bone_perf_={};next_perf_log_={};
        appearance_hits_=attachment_layout_changes_=bone_forced_=bone_native_=bone_exact_=0;
        remove_recognition();
        clear_torch();clear_attachment();actor_state_={};adopted_=false;peer_identity_.clear();motion_filter_.clear();
        interaction_fresh_.clear();peer_name_.clear();peer_faction_.clear();
        xr_delete(body_query_);body_stance_=~0u;
        if(spatial_registered_){SpatialBase::spatial_unregister();spatial_registered_=false;}
        if(initialized_){CstDestroyRemoteIdentity();initialized_=false;}
    }
    // Roll back before adoption, when no engine object list owns this object.
    void rollback(){net_Destroy();}
};

namespace csce_native_factory {
// Reserve through the local server allocator; never reuse a network peer ID.
template<class Pose>
CstRemotePlayerObject* create(CLevel& level,const char* name,
    const std::string& model,const Pose& pose){
    // Managed replicas represent living participants only. The server still
    // reports dead lifecycle rows, but those must never allocate a proxy.
    if(!pose.alive||!level.Server||!level.game_configured||!IsGameTypeSingle()||!level.CurrentControlEntity())return nullptr;
    u64 ticket=0;
    const auto id=level.Server->CstReservePeerId(ticket);
    if(id==u16(-1)||!ticket)return nullptr;
    if(level.Objects.net_Find(id)||level.Server->ID_to_entity(id)||id==level.CurrentControlEntity()->ID()){
        level.Server->CstReleasePeerId(id,ticket);return nullptr;
    }
    auto* object=xr_new<CstRemotePlayerObject>();
    if(!object->prepare(id,name,model,{pose.id,pose.binding,pose.incarnation})){
        xr_delete(object);level.Server->CstReleasePeerId(id,ticket);return nullptr;
    }
    if(!object->apply_pose(pose)||!level.Objects.CstAdoptTransient(object)){
        object->rollback();xr_delete(object);level.Server->CstReleasePeerId(id,ticket);return nullptr;
    }
    object->own_reservation(level,id,ticket);
    if(!object->publish(level)){object->setDestroy(true);return nullptr;}
    return object;
}
inline CstRemotePlayerObject* find(CLevel& level,u16 id,std::uintptr_t instance,u64 ticket){
    if(id==u16(-1)||!instance||!level.Server)return nullptr;
    auto* found=level.Objects.net_Find(id);
    if(!found||reinterpret_cast<std::uintptr_t>(found)!=instance||
       found==level.CurrentControlEntity()||level.Server->ID_to_entity(id))return nullptr;
    auto* object=dynamic_cast<CstRemotePlayerObject*>(found);
    return object&&object->owns_reservation(level,ticket)?object:nullptr;
}
inline bool retire(CLevel& level,u16 id,std::uintptr_t instance,u64 ticket){
    auto* object=find(level,id,instance,ticket);
    if(!object)return false;
    object->retire_presentation();
    if(!object->getDestroy())object->setDestroy(true);
    // Normal CObjectList destruction unregisters before returning the ID.
    return true;
}
}
