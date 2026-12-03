#pragma once
#include "cst_runtime_activation.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace cst_runtime {
inline std::string read_env(const char* key){
    char value[128]={};
    const DWORD n=GetEnvironmentVariableA(key,value,static_cast<DWORD>(sizeof(value)));
    return n&&n<sizeof(value)?std::string(value,n):std::string{};
}
inline Config current_config(){
    return {read_env("CST_RUNTIME_PROFILE"),read_env("CST_IP"),
            read_env("CST_NAME"),read_env("CST_HANDOFF_TICKET")};
}
inline Activation& controller(){
    // Shared across xrGame translation units. Only the engine/main-menu
    // thread may mutate it; no lobby helper or network thread owns this state.
    static Activation instance=[](){
        Activation a;
        const auto config=current_config();
        const auto marker=read_env("CST_RUNTIME_MANAGED");
        a.initialize(!marker.empty()||!config.role.empty(),config);
        return a;
    }();
    return instance;
}
inline bool permit_start(){
    return controller().permit(current_config(),true);
}
}
#endif
