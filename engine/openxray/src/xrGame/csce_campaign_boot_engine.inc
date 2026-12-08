// Called once from the native main menu. Never remount a profile, download
// a file or overwrite a save. Only an explicit fresh-host plan may start a new game.
#include "csce_campaign_boot.hpp"
#include "csce_checkpoint.hpp"
#include "saved_game_wrapper.h"
#include <fstream>
#include <filesystem>

namespace {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
static const char* cst_boot_result="No automatic checkpoint request";
static bool cst_boot_finished=false;

static bool cst_cached_save(const std::filesystem::path& path,const csce_boot::Plan& plan){
    const DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||
       (attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
    std::error_code ec;
    if(std::filesystem::file_size(path,ec)!=plan.size||ec)return false;
    std::ifstream input(path,std::ios::binary);
    std::string bytes(static_cast<std::size_t>(plan.size),'\0');
    if(!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||
       input.peek()!=std::char_traits<char>::eof())return false;
    return csce_checkpoint::header_ok(bytes)&&csce_boot::matches(plan,bytes);
}
static bool cst_cached_engine_save(const std::string& name,const csce_boot::Plan& plan){
    string_path filename{};
    const std::string file=name+".sav";
    if(!FS.update_path(filename,"$game_saves$",file.c_str(),false))return false;
    // Confirm the engine's own indexed data matches the physical file.
    // The existing save reader still decides whether the native header is valid.
    IReader* reader=FS.r_open(filename);
    if(!reader)return false;
    struct Close{IReader*& r;~Close(){FS.r_close(r);}} close{reader};
    if(reader->length()!=plan.size)return false;
    const std::string bytes(reinterpret_cast<const char*>(reader->pointer()),reader->length());
    return csce_checkpoint::header_ok(bytes)&&csce_boot::matches(plan,bytes)&&
        CSavedGameWrapper::valid_saved_game(*reader);
}
#endif
}

const char* cst_boot_status(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    return cst_boot_result;
#else
    return "Automatic checkpoint loading unavailable";
#endif
}
bool cst_boot_cached_checkpoint(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(cst_boot_finished||g_pGameLevel||GEnv.isDedicatedServer)return false;
    cst_boot_finished=true; // Inspect the startup request only once per process.
    const auto raw=csce_runtime::read_env("CST_BOOT_PLAN");
    if(raw.empty())return false;
    csce_boot::Plan plan;
    if(!csce_boot::decode(raw,plan)||!ClearSkyMode||
       csce_runtime::controller().phase()!=csce_runtime::Phase::Armed||
       !cst_profile_verified()){
        cst_boot_result="Checkpoint startup refused - verify profile";
    }else{
        const bool host=csce_runtime::read_env("CST_RUNTIME_PROFILE")=="lan_host";
        const auto marker=csce_runtime::read_env("CST_BOOT_NEW");
        const auto action=csce_boot::start_action(plan,marker,host);
        if(action==csce_boot::StartAction::Refuse){
            cst_boot_result="Campaign startup action refused";
            Msg("[CSCE] %s",cst_boot_result);return false;
        }
        if(action==csce_boot::StartAction::NewHost){
            if(!csce_runtime::read_env("CST_BOOT_FILE").empty()){
                cst_boot_result="Conflicting checkpoint - startup refused";
                Msg("[CSCE] %s",cst_boot_result);return false;
            }
            // Explicit opt-in diagnostic: preserve the armed network plan
            // and let the player use the original New Game menu instead.
            if(csce_runtime::read_env("CST_MANUAL_START")=="1"){
                cst_boot_result="Manual host start - choose New Game";
                Msg("[CSCE] %s",cst_boot_result);return false;
            }
            // Use the original Clear Sky new-game path. The current native
            // difficulty setting is retained; no automatic story mutations.
            cst_boot_result="Starting host campaign introduction";
            Msg("[CSCE] Starting new host campaign %s",plan.campaign.c_str());
            Console->Execute("start server(all/single/alife/new) client(localhost)");
            Console->Execute("main_menu off");
            return true;
        }
        if(action==csce_boot::StartAction::Manual){
            cst_boot_result=host?"No checkpoint - manual recovery":"Waiting for host checkpoint - manual flow";
            Msg("[CSCE] %s",cst_boot_result);return false;
        }
        try{
            namespace fs=std::filesystem;
            string_path directory{};
            if(!FS.update_path(directory,"$game_saves$","",false)){
                cst_boot_result="Save directory unavailable";return false;
            }
            const auto selected=csce_runtime::read_env("CST_BOOT_FILE");
            if(!selected.empty()){
                if(!csce_boot::imported_name(selected)||
                   !cst_cached_save(fs::path(directory)/(selected+".sav"),plan)||
                   !cst_cached_engine_save(selected,plan)){
                    cst_boot_result="Transferred checkpoint invalid - manual flow";
                    Msg("[CSCE] %s",cst_boot_result);return false;
                }
                cst_boot_result="Transferred checkpoint loading";
                const std::string command="start server("+selected+"/single/alife/load)";
                Console->Execute(command.c_str());return true;
            }
            unsigned entries=0,checked=0;
            for(const auto& item:fs::directory_iterator(fs::path(directory))){
                if(++entries>4096)break;
                if(item.path().extension()!=L".sav")continue;
                const auto name=item.path().stem().string();
                if(!csce_boot::imported_name(name))continue;
                if(++checked>32)break;
                if(!cst_cached_save(item.path(),plan)||!cst_cached_engine_save(name,plan))continue;
                cst_boot_result="Verified checkpoint loading";
                Msg("[CSCE] Loading checkpoint for %s, revision %llu",plan.campaign.c_str(),
                    static_cast<unsigned long long>(plan.revision));
                // Names are restricted to our own cst_team_<digits> imports.
                // Match the native LoadLastSave command path, not a custom loader.
                const std::string command="start server("+name+"/single/alife/load)";
                Console->Execute(command.c_str());
                return true;
            }
            cst_boot_result="Matching checkpoint not cached - manual flow";
        }catch(...){cst_boot_result="Checkpoint lookup failed - manual flow";}
    }
    Msg("[CSCE] %s",cst_boot_result);
#endif
    return false;
}
