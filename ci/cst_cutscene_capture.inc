// Included from level_script.cpp. Observe only absolute script cameras.
// The original camera manager remains responsible for playback and callbacks.
#include "cst_cutscene.hpp"
namespace {
struct CstCameraCapture {
    cst_cutscene::Sample sample;
    const void* actor=nullptr;
    const void* effector=nullptr;
    int id=0;
    bool seen=false;
    cst_cutscene::Clock::time_point added{};
} cst_camera;
}
void cst_camera_reset(){
    cst_camera.sample.active=false;cst_camera.sample.key=0;
    cst_camera.actor=nullptr;cst_camera.effector=nullptr;cst_camera.seen=false;
}
void cst_camera_started(const char* name,int id,const void* effector){
    if(!ClearSkyMode||!g_pGameLevel||!Actor())return;
    const auto key=cst_cutscene::camera_key(name,id);
    if(!key)return;
    ++cst_camera.sample.serial;
    cst_camera.sample.key=key;cst_camera.sample.active=true;
    cst_camera.actor=Actor();cst_camera.effector=effector;cst_camera.id=id;
    cst_camera.seen=false;cst_camera.added=cst_cutscene::Clock::now();
}
cst_cutscene::Sample cst_camera_sample(){
    if(!cst_camera.sample.active)return cst_camera.sample;
    if(!g_pGameLevel||!Actor()||cst_camera.actor!=Actor()){
        cst_camera_reset();return cst_camera.sample;
    }
    const auto* current=Actor()->Cameras().GetCamEffector((ECamEffectorType)cst_camera.id);
    if(current==cst_camera.effector)cst_camera.seen=true;
    else if(cst_camera.seen||cst_cutscene::Clock::now()-cst_camera.added>std::chrono::milliseconds(500))
        cst_camera_reset();
    return cst_camera.sample;
}
