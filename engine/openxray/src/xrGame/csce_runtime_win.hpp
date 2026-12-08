#pragma once
#include "csce_runtime_activation.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace csce_runtime {
inline std::string read_env(const char* key){
    char value[128]={};
    const DWORD n=GetEnvironmentVariableA(key,value,static_cast<DWORD>(sizeof(value)));
    return n&&n<sizeof(value)?std::string(value,n):std::string{};
}
inline Config current_config(){
    const auto role=read_env("CST_RUNTIME_PROFILE");
    const auto marker=read_env("CST_RUNTIME_MANAGED");
    const auto event=read_env("CST_NATIVE_RETURN_EVENT");
    const bool ready=marker=="1"&&read_env("CST_PORT")=="27040"&&event.rfind("Local\\CST.Return.",0)==0;
    return {ready?role:std::string{},read_env("CST_IP"),read_env("CST_NAME"),read_env("CST_HANDOFF_TICKET")};
}
inline Activation& controller(){
    // Shared across xrGame translation units. Only the engine/main-menu
    // thread may mutate it; no lobby helper or network thread owns this state.
    static Activation instance=[](){
        Activation a;
        const auto config=current_config();
        const auto marker=read_env("CST_RUNTIME_MANAGED");
        a.initialize(!marker.empty()||!read_env("CST_RUNTIME_PROFILE").empty(),config);
        return a;
    }();
    return instance;
}
inline bool& world_ready(){static bool ready=false;return ready;}
inline bool permit_start(){
    return controller().permit(current_config(),world_ready());
}
inline bool clear_connection_environment(){
    bool ok=true;
    for(const char* key:{"CST_IP","CST_PORT","CST_NAME","CST_HANDOFF_TICKET"}){
        SetLastError(ERROR_SUCCESS);
        if(!SetEnvironmentVariableA(key,nullptr)&&GetLastError()!=ERROR_ENVVAR_NOT_FOUND)ok=false;
    }
    if(!ok)controller().environment_cleanup_failed();
    return ok;
}
}
#endif
