// Included in the Windows xrGame frame integration after engine headers.
// A remote participant must never be spawned as the single-player CActor.
// This factory accepts a locally reserved engine ID, not a peer's native ID.
class CstRemotePlayerObject final : public CGameObject {
    bool spatial_registered_=false;
    bool initialized_=false;
    unsigned previous_motion_=~0u;
    Fbox fallback_box_{};
public:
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
        if(Visual()&&getVisible()&&!getDestroy())
            GEnv.Render->add_Visual(context,root,Visual(),XFORM());
    }
    bool prepare(u16 id,const char* name,const std::string& model){
        if(initialized_||id==u16(-1)||!name||!*name||
           model.empty()||!FS.exist("$game_meshes$",model.c_str()))return false;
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
        fallback_box_.min.set(-.35f,0.f,-.35f);
        fallback_box_.max.set(.35f,1.8f,.35f);
        return true;
    }
    template<class Pose>
    bool apply_pose(const Pose& p){
        if(!initialized_||getDestroy()||!Visual()||
           !std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(p.yaw))return false;
        auto* anim=Visual()->dcast_PKinematicsAnimated();
        if(!anim)return false;
        if(previous_motion_!=p.motion){
            auto play=[&](const char* name){
                const auto cycle=anim->ID_Cycle_Safe(name);
                return cycle.valid()&&anim->PlayCycle(cycle,previous_motion_!=~0u?TRUE:FALSE);
            };
            const char* legs=p.motion==1?"norm_walk_fwd_0":
                (p.motion==2||p.motion==3)?"norm_run_fwd_0":p.motion==4?"cr_idle_0":"norm_idle_0";
            if(previous_motion_==~0u||((previous_motion_==4)!=(p.motion==4))){
                if(!play(p.motion==4?"cr_torso_0_idle_0":"norm_torso_0_idle_0"))
                    play("norm_torso_0_aim_0");
            }
            if(previous_motion_==~0u)play("head_idle_0");
            if(!play(legs)&&!play("norm_idle_0"))return false;
            previous_motion_=p.motion;
        }
        anim->UpdateTracks();
        if(auto* bones=Visual()->dcast_PKinematics()){
            bones->CalculateBones_Invalidate();bones->CalculateBones();
        }
        XFORM().rotateY(p.yaw);Position().set(p.x,p.y,p.z);
        Center(spatial.sphere.P);spatial.sphere.R=Radius();
        setVisible(true);
        if(!spatial_registered_){SpatialBase::spatial_register();spatial_registered_=true;}
        else SpatialBase::spatial_move();
        return true;
    }
    void net_Destroy() override {
        if(spatial_registered_){SpatialBase::spatial_unregister();spatial_registered_=false;}
        if(initialized_){CstDestroyRemoteIdentity();initialized_=false;}
    }
    // Roll back before adoption, when no engine object list owns this object.
    void rollback(){net_Destroy();}
};

namespace cst_native_factory {
// The caller must own a live reservation from the local xrServer ID
// allocator. The allocation/release lifecycle is deliberately not yet
// connected to normal gameplay, pending validation of save/load resets.
template<class Pose>
CstRemotePlayerObject* create(CLevel& level,u16 reserved_id,const char* name,
    const std::string& model,const Pose& pose){
    if(!level.Server||!level.game_configured||!IsGameTypeSingle()||
       reserved_id==u16(-1)||level.Objects.net_Find(reserved_id)||
       level.Server->ID_to_entity(reserved_id))return nullptr;
    auto* actor=level.CurrentControlEntity();
    if(!actor||reserved_id==actor->ID())return nullptr;
    auto* object=xr_new<CstRemotePlayerObject>();
    if(!object->prepare(reserved_id,name,model)){
        xr_delete(object);return nullptr;
    }
    if(!object->apply_pose(pose)||!level.Objects.CstAdoptTransient(object)){
        object->rollback();xr_delete(object);return nullptr;
    }
    return object;
}
inline bool retire(CLevel& level,u16 id,std::uintptr_t instance){
    auto* found=level.Objects.net_Find(id);
    if(!found||reinterpret_cast<std::uintptr_t>(found)!=instance||
       found==level.CurrentControlEntity()||level.Server==nullptr||
       level.Server->ID_to_entity(id))return false;
    auto* object=dynamic_cast<CstRemotePlayerObject*>(found);
    if(!object)return false;
    if(!object->getDestroy())object->setDestroy(true);
    // Normal CObjectList destruction follows. The ID reservation must be
    // released by its owner only after unregister and before allocator reset.
    return true;
}
}
