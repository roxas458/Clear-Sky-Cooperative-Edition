// Included from xr_ioc_cmd.cpp. This deliberately does not replay user.ltx
// or reset renderer/audio/input while those subsystems are running.
#include "csce_profile_consumers.hpp"
namespace {
csce_consumers::SettingsOwner cst_settings_owner;
static std::string cst_settings_root(){
    string_path path{};
    if(!FS.path_exist("$app_data_root$")||
        !FS.update_path(path,"$app_data_root$","",false))return {};
    return path;
}
}
void cst_capture_settings_owner(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(!cst_settings_owner.capture(cst_settings_root()))
        Msg("[CSCE] Startup settings owner unavailable or changed");
#endif
}
static bool cst_default_config_write_allowed(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    // Preserve original early startup behavior until the user script is read.
    if(cst_settings_owner.captured()&&!cst_settings_owner.matches(cst_settings_root())){
        Msg("[CSCE] Default config save refused: settings belong to another profile");
        return false;
    }
#endif
    return true;
}
