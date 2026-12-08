// Included from Level.cpp after the engine hook and boot integration.
#include "csce_shared_start.hpp"

#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
namespace {
csce_shared_start::FirstSave first_save;
bool cst_fresh_host(){
    return ClearSkyMode&&g_pGameLevel&&csce_shared_start::first_checkpoint_host(
        csce_runtime::read_env("CST_RUNTIME_PROFILE"),
        csce_runtime::read_env("CST_BOOT_PLAN"),
        csce_runtime::controller().phase()==csce_runtime::Phase::Started);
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
    auto& hook=csce_engine::hook;
    if(!hook.checkpoint_request||!hook.checkpoint_status||
       !hook.checkpoint_request(2,path)){
        Msg("[CSCE] First checkpoint not queued. Save again once connected.");
        return;
    }
    first_save.queued();
    hook.watching_checkpoint=true;
    Msg("[CSCE] First shared checkpoint queued; use cst_campaign status.");
#endif
}
