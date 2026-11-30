"""CST 0.10.4: initialize player skeletons with real idle tracks, then animate legs."""
from pathlib import Path

def edit(path, replacements):
    p=Path(path)
    s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: unexpected anchor ({s.count(old)}): {old[:90]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

edit("src/server.cpp",[("Clear Sky Together 0.10.3 |","Clear Sky Together 0.10.4 |")])
edit("CMakeLists.txt",[("VERSION 0.10.3","VERSION 0.10.4")])
edit("src/cst_launcher.cpp",[
    ('[CST 0.10.3]','[CST 0.10.4]'),
    ('setvar(L"CST_ANIMATIONS",L"0");','setvar(L"CST_ANIMATIONS",visual?L"1":L"0");'),
])
hook="upstream/src/xrGame/cst_engine_hook.hpp"
edit(hook,[
    ('#include <algorithm>','#include <algorithm>\n#include <initializer_list>'),
    ('[CST 0.10.3] frame hook active:','[CST 0.10.4] frame hook active:'),
    ('''    bool animate;
public:
    const unsigned outfit;''',
     '''    bool animate;
    bool player_model;
    bool pose_initialized=false;
    unsigned previous_motion=7;
    bool play_first(IKinematicsAnimated& anim,std::initializer_list<const char*> names,bool mix,const char* part) {
        for(const auto* name:names) {
            const auto id=anim.ID_Cycle_Safe(name);
            if(!id.valid()) continue;
            if(anim.PlayCycle(id,mix?TRUE:FALSE)) {
                Msg("[CST] player pose %s: %s",part,name);
                return true;
            }
        }
        Msg("[CST] player pose missing: %s",part);
        return false;
    }
    void update_player_pose(IKinematicsAnimated& anim,unsigned motion) {
        if(!animate) motion=0;
        if(motion>6) motion=0;
        const bool crouched=motion==4;
        const bool posture_changed=!pose_initialized || ((previous_motion==4)!=crouched);
        if(posture_changed) {
            if(crouched)
                play_first(anim,{"cr_torso_0_idle_0","cr_torso_0_aim_0","norm_torso_0_aim_0"},pose_initialized,"torso");
            else
                play_first(anim,{"norm_torso_0_idle_0","norm_torso_0_aim_0","norm_torso_1_idle_0"},pose_initialized,"torso");
        }
        if(!pose_initialized) play_first(anim,{"head_idle_0"},false,"head");
        if(!pose_initialized || previous_motion!=motion) {
            bool played=false;
            switch(motion) {
                case 1: played=play_first(anim,{"norm_walk_fwd_0","norm_idle_0"},pose_initialized,"walk"); break;
                case 2:
                case 3: played=play_first(anim,{"norm_run_fwd_0","norm_walk_fwd_0","norm_idle_0"},pose_initialized,"run"); break;
                case 4: played=play_first(anim,{"cr_idle_0","cr_idle_1","norm_idle_0"},pose_initialized,"crouch"); break;
                // Keep an upright idle for unverified jump/climb assets.
                default: played=play_first(anim,{"norm_idle_0","norm_idle_1"},pose_initialized,"legs"); break;
            }
            if(!played) Msg("[CST] no verified locomotion cycle for model %s",profile.model.c_str());
        }
        previous_motion=motion;
        pose_initialized=true;
    }
public:
    const unsigned outfit;'''),
    ('''Proxy(ISpatial_DB& space, IRenderVisual* source, const cst_profile::Profile& cfg, unsigned style, bool anim):SpatialBase(space),profile(cfg),animate(anim),outfit(style) {''',
     '''Proxy(ISpatial_DB& space, IRenderVisual* source, const cst_profile::Profile& cfg, unsigned style, bool anim,bool player=false):SpatialBase(space),profile(cfg),animate(anim),player_model(player),outfit(style) {'''),
    ('''        if(!renderable.visual && source) renderable.visual=GEnv.Render->model_Duplicate(source);
        spatial.type=STYPE_RENDERABLE;''',
     '''        // A first-person actor visual is not a suitable substitute for a third-person player.
        if(!renderable.visual && source && !player_model) renderable.visual=GEnv.Render->model_Duplicate(source);
        if(player_model) Msg("[CST] player model %s: %s",cfg.model.c_str(),renderable.visual?"loaded":"unavailable");
        spatial.type=STYPE_RENDERABLE;'''),
    ('''        if(animate) {
            if(auto* anim=renderable.visual->dcast_PKinematicsAnimated()) {
                animation.update(p.motion,profile,[&](const std::string& name){
                    const auto id=anim->ID_Cycle_Safe(name.c_str());
                    if(!id.valid()) { Msg("[CST] missing cycle %s",name.c_str()); return false; }
                    return anim->PlayCycle(id,TRUE)!=nullptr;
                });
                anim->UpdateTracks();
                if(auto* bones=renderable.visual->dcast_PKinematics()) {
                    bones->CalculateBones_Invalidate(); bones->CalculateBones();
                }
            }
        }''',
     '''        // A newly spawned animated skeleton has no active blend tracks.
        // Initialize idle legs/torso/head even when locomotion animation is disabled.
        if(auto* anim=renderable.visual->dcast_PKinematicsAnimated()) {
            if(player_model) update_player_pose(*anim,p.motion);
            else if(animate) animation.update(p.motion,profile,[&](const std::string& name){
                const auto id=anim->ID_Cycle_Safe(name.c_str());
                if(!id.valid()) { Msg("[CST] missing cycle %s",name.c_str()); return false; }
                return anim->PlayCycle(id,TRUE)!=nullptr;
            });
            if(player_model || animate) anim->UpdateTracks();
        }
        // Calculate the actual bones before the first render, including idle-only mode.
        if(auto* bones=renderable.visual->dcast_PKinematics()) {
            bones->CalculateBones_Invalidate(); bones->CalculateBones();
        }'''),
    ('''        spatial.sphere.set(center,sphere.R);
        if(!registered) { spatial_register(); registered=true; } else spatial_move();''',
     '''        spatial.sphere.set(center,sphere.R);
        if(!registered) {
            if(player_model) Msg("[CST] proxy placement id=%u world=(%.3f %.3f %.3f) center=(%.3f %.3f %.3f) radius=%.3f",
                p.id,pos.x,pos.y,pos.z,center.x,center.y,center.z,sphere.R);
            spatial_register(); registered=true;
        } else spatial_move();'''),
    ('''new Proxy(*actor->GetSpatialData().space,actor->GetRenderData().visual,profiles[peer.outfit],peer.outfit,animate)''',
     '''new Proxy(*actor->GetSpatialData().space,nullptr,profiles[peer.outfit],peer.outfit,animate,true)'''),
])
runtime=Path("ci-runtime")
readme=runtime/"CST_0.10.3_README.txt"
s=readme.read_text(encoding="utf-8")
s=s.replace("CST 0.10.3 - Player Replication / local two-client experimental test","CST 0.10.4 - Player pose hotfix / local two-client experimental test",1)
s=s.replace("Animation is off pending asset-specific validation.","Idle pose initialization and experimental leg cycles are enabled for player models. Missing animation names are logged; actual asset compatibility needs an in-game test.",1)
s+="\n0.10.4: Keep existing cst_profiles. Check both players while standing/walking. Inspect logs for player model, player pose and proxy placement. Do not edit the Y coordinate until the model pose has been verified.\n"
(runtime/"CST_0.10.4_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.10.4 applied: player skeleton initialization, idle and leg cycles, third-person assets only")
