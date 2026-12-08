// Included from Level.cpp after the engine hook and boot integration.
#include "cst_shared_start.hpp"

#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
namespace {
cst_shared_start::FirstSave first_save;
bool cst_fresh_host(){
    return ClearSkyMode&&g_pGameLevel&&cst_shared_start::first_checkpoint_host(
        cst_runtime::read_env("CST_RUNTIME_PROFILE"),
        cst_runtime::read_env("CST_BOOT_PLAN"),
        cst_runtime::controller().phase()==cst_runtime::Phase::Started);
}
}
#endif

void cst_first_save_intent(const char* name){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(name)first_save.arm(cst_fresh_host(),name);
#endif
}
void cst_first_save_written(const char* name,const char* path){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(!name||!path||!cst_fresh_host()||!first_save.written(name))return;
    if(!cst_profile_verified())return;
    auto& hook=cst_engine::hook;
    if(!hook.checkpoint_request||!hook.checkpoint_status||
       !hook.checkpoint_request(2,path)){
        Msg("[CST] First checkpoint not queued. Save again once connected.");
        return;
    }
    first_save.queued();
    hook.watching_checkpoint=true;
    Msg("[CST] First shared checkpoint queued; use cst_campaign status.");
#endif
}
