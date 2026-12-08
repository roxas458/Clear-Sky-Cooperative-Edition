// Included from console_commands.cpp, after g_last_saved_game is defined.
#include "csce_profile_consumers.hpp"
namespace {
csce_consumers::SaveOwner cst_last_save_owner;
static std::string cst_consumer_alias(const char* alias){
    string_path path{};
    if(!FS.path_exist(alias)||!FS.update_path(path,alias,"",false))return {};
    return path;
}
}
void cst_reconcile_last_save(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    std::string name=g_last_saved_game;
    if(!cst_last_save_owner.reconcile(cst_consumer_alias("$game_saves$"),name)||name.empty())
        *g_last_saved_game=0;
#endif
}
void cst_remember_last_save(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(!cst_last_save_owner.remember(cst_consumer_alias("$game_saves$")))
        *g_last_saved_game=0;
#endif
}
