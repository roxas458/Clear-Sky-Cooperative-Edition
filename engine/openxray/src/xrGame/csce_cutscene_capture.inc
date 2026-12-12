// Included from level_script.cpp. Observe only absolute script cameras.
// The original camera manager remains responsible for playback and callbacks.
#include "csce_cutscene.hpp"
namespace {
// Camera callbacks run outside the cooperative frame, including teardown.
// Actor() asserts on a missing actor, so it cannot be a presence check.
CActor* cst_camera_actor(){
    if(!ClearSkyMode||!g_pGameLevel||!Level().cst_hud_world.ready()||
       !Level().game||!Level().game_configured||!IsGameTypeSingle()||!g_actor||
       Level().CurrentControlEntity()!=g_actor||g_actor->getDestroy()||!g_actor->cst_incarnation())
        return nullptr;
    return g_actor;
}
struct CstCameraCapture {
    csce_cutscene::Sample sample;
    const void* actor=nullptr;
    const void* effector=nullptr;
    int id=0;
    bool seen=false;
    csce_cutscene::Clock::time_point added{};
} cst_camera;
}
void cst_camera_reset(){
    cst_camera.sample.active=false;cst_camera.sample.key=0;cst_camera.sample.pose={};
    cst_camera.actor=nullptr;cst_camera.effector=nullptr;cst_camera.seen=false;
}
void cst_camera_started(const char* name,int id,const void* effector){
    auto* actor=cst_camera_actor();
    if(!actor||!effector)return;
    const auto key=csce_cutscene::camera_key(name,id);
    if(!key)return;
    ++cst_camera.sample.serial;
    cst_camera.sample.key=key;cst_camera.sample.active=true;
    cst_camera.actor=actor;cst_camera.effector=effector;cst_camera.id=id;
    cst_camera.seen=false;cst_camera.added=csce_cutscene::Clock::now();
}
csce_cutscene::Sample cst_camera_sample(){
    if(!cst_camera.sample.active)return cst_camera.sample;
    auto* actor=cst_camera_actor();
    if(!actor||cst_camera.actor!=actor){
        cst_camera_reset();return cst_camera.sample;
    }
    const auto* current=actor->Cameras().GetCamEffector((ECamEffectorType)cst_camera.id);
    cst_camera.sample.pose={};
    if(current==cst_camera.effector){
        cst_camera.seen=true;
        const auto& camera=actor->Cameras();
        const auto p=camera.Position(),d=camera.Direction(),n=camera.Up();
        csce_cutscene::Pose pose;
        pose.map=Level().name().c_str();
        pose.v={p.x,p.y,p.z,d.x,d.y,d.z,n.x,n.y,n.z,camera.Fov()};
        if(pose.valid())cst_camera.sample.pose=std::move(pose);
    }
    else if(cst_camera.seen||csce_cutscene::Clock::now()-cst_camera.added>std::chrono::milliseconds(500))
        cst_camera_reset();
    return cst_camera.sample;
}


// Optional guest-side visual preview, main game thread only. No script
// callback, actor movement, input lock, or lifetime-owned camera effector.
namespace {
bool cst_follow_enabled=false;
csce_cutscene::View cst_follow_view;
csce_cutscene::Clock::time_point cst_follow_received{};
const CActor* cst_follow_actor=nullptr;
}
void cst_camera_follow_reset(){
    cst_follow_enabled=false;cst_follow_view={};cst_follow_actor=nullptr;
    cst_follow_received={};
}
void cst_camera_follow_update(bool guest,const csce_cutscene::View& view){
    cst_follow_view={};cst_follow_actor=nullptr;
    if(!cst_follow_enabled||!guest||!view.scene.pose.valid())return;
    auto* actor=cst_camera_actor();
    if(!actor)return;
    cst_follow_view=view;cst_follow_actor=actor;
    cst_follow_received=csce_cutscene::Clock::now();
}
void cst_camera_follow_command(const char* args){
    const std::string command=args?args:"";
    if(command=="off"){
        cst_camera_follow_reset();Msg("[CSCE camera] Preview off");
    }else if(command=="on"&&cst_camera_actor()){
        cst_follow_enabled=true;
        Msg("[CSCE camera] Guest preview enabled for this session; use cst_camera_follow off to stop.");
    }else Msg("[CSCE camera] cst_camera_follow on | off (guest camera preview, no story replay)");
}
void cst_camera_follow_apply(SCamEffectorInfo& info,const CActorCameraManager* manager,bool local_absolute){
    if(!cst_follow_enabled||!cst_follow_actor)return;
    auto* actor=cst_camera_actor();
    if(!actor||cst_follow_actor!=actor||
       manager!=&actor->Cameras()||Device.Paused()||info.dont_apply)return;
    const auto age=csce_cutscene::Clock::now()-cst_follow_received;
    if(!csce_cutscene::may_follow(true,true,local_absolute,cst_follow_view,Level().name().c_str(),age))return;
    const auto& v=cst_follow_view.scene.pose.v;
    info.p.set(v[0],v[1],v[2]);info.d.set(v[3],v[4],v[5]);info.n.set(v[6],v[7],v[8]);
    info.d.normalize();info.n.normalize();
    info.r.crossproduct(info.n,info.d);info.r.normalize();
    info.n.crossproduct(info.d,info.r);
    info.fFov=v[9];
}
