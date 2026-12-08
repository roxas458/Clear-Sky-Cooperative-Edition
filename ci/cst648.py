"""CST 0.64.8: world persistence."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
gui=Path("src/cst_coop_menu.cpp")
menu=root/"ui/UIMMShniaga.cpp"
header=root/"ui/UIMMShniaga.h"
# Keep durable observations separate from live game authority.
copyfile("ci/cst_world_archive.hpp","src/cst_world_archive.hpp")
copyfile("ci/world_archive_test.cpp","tests/world_archive_test.cpp")
edit(server,'#include "cst_unified_alife.hpp"','#include "cst_unified_alife.hpp"\n#include "cst_world_archive.hpp"')
edit(server,'    cst_unified::DynamicStore dynamic_world;',
    '    cst_unified::DynamicStore dynamic_world;\n    cst_world_archive::Archive<cst_persist::Disk> world_archive;')
edit(server,'                world.character_profiles.attach(world.disk,world.campaign);',
    '                world.character_profiles.attach(world.disk,world.campaign);\n                world.world_archive.attach(world.disk,campaign_id,designated_host);')
edit(server,'    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){',
    '''    if(op=="WORLDARCHIVE"){
        std::string action,raw;uint64_t revision=0;
        if(!(in>>action))return "ERR archive_arguments";
        const auto now=cst_world_archive::Clock::now();
        const auto& save=world.checkpoint;
        if(action=="STATUS"&&end(in))return world.world_archive.status(save.revision,save.published);
        if(action=="COMPARE"&&end(in))return world.world_archive.compare(save.revision,save.published,world.host,world.zone,world.dynamic_world,now);
        if(action=="CAPTURE"&&(in>>raw)&&end(in)&&cst_authority::number(raw,revision))
            return world.world_archive.capture(id,world.host,revision,save.revision,save.published,
                world.players.at(id).level,world.zone,world.dynamic_world,now);
        return "ERR archive_arguments";
    }
    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_world_archive_test tests/world_archive_test.cpp)\nadd_test(NAME world_archive COMMAND cst_world_archive_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.7"','version="0.64.8"')
edit("src/cst_coop_menu.cpp","0.64.7","0.64.8",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.7",','row("CLEAR SKY TOGETHER 0.64.8",')
edit(hook,"[CST 0.64.7] frame hook active:","[CST 0.64.8] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.7","0.64.8")
old=Path("ci-runtime/CST_0.64.7_README.txt")
new=old.with_name("CST_0.64.8_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.7 - Shared Objects","0.64.8 - World Persistence",1)+"""

World Persistence: durable checkpoint-bound host observations, restart
recovery and comparison against fresh world feeds. Historical telemetry
never becomes native live authority. See WORLD_PERSISTENCE_0648.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.7","0.64.8")+
    "\n0.64.8: архив наблюдаемого мира с привязкой к контрольному сохранению, восстановление архива и сверка свежих данных.\n",encoding="utf-8")
copyfile("ci/WORLD_PERSISTENCE_0648.md","ci-runtime/WORLD_PERSISTENCE_0648.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
# Runtime activation is owned by xrGame and shared by the menu and level hook.
copyfile("ci/cst_runtime_activation.hpp",root/"cst_runtime_activation.hpp")
copyfile("ci/cst_runtime_win.hpp",root/"cst_runtime_win.hpp")
copyfile("ci/cst_profile_switch.hpp",root/"cst_profile_switch.hpp")
copyfile("ci/cst_profile_fs.hpp",root/"cst_profile_fs.hpp")
copyfile("ci/cst_runtime_activation.hpp","src/cst_runtime_activation.hpp")
copyfile("ci/cst_runtime_activation_test.cpp","tests/cst_runtime_activation_test.cpp")
copyfile("ci/cst_profile_switch_test.cpp","tests/cst_profile_switch_test.cpp")
edit(hook,'#include "cst_zone_mailbox.hpp"','#include "cst_zone_mailbox.hpp"\n#include "cst_runtime_win.hpp"\n#include "cst_profile_fs.hpp"\nbool cst_profile_verified();')
edit(hook,'if(gate!=last_gate) {','cst_runtime::world_ready()=(gate==0);\n        if(gate!=last_gate) {')
edit(hook,'        attempted=true;',
    '''        if(!cst_runtime::permit_start())return;
        if(cst_runtime::controller().managed()&&!::cst_profile_verified()){
            cst_runtime::controller().profile_invalid();
            Msg("[CST] Runtime activation refused: mounted profile aliases do not match");
            return;
        }
        attempted=true;''')
edit(hook,'        Msg("[CST] network bridge started");',
    '''        cst_runtime::controller().bridge_started();
        Msg("[CST] network bridge started");''')
# Record the real bridge teardown result from the existing CLevel destructor.
# cst_stop joins the worker before FreeLibrary; retain that order.
edit(hook,'        if(module) FreeLibrary(module);',
    '''        const bool unloaded=!module||FreeLibrary(module)!=FALSE;
        cst_runtime::controller().note_shutdown(unloaded);''')
edit(hook,'        if(!attempted) setup();',
    '''        if(cst_runtime::controller().blocked())return;
        if(!attempted) setup();''')
# This wrapper lives in Level.cpp, the translation unit that owns Hook.
# Never touch old-world objects from the main menu; verify teardown only.
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("""
bool cst_profile_verified() {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    try{
        const auto role=cst_profile::role(cst_runtime::read_env("CST_RUNTIME_PROFILE"));
        if(role!=cst_profile::Role::LanHost&&role!=cst_profile::Role::LanGuest)return false;
        wchar_t exe[32768]={};
        const DWORD size=GetModuleFileNameW(nullptr,exe,32768);
        if(!size||size>=32768)return false;
        const auto root=std::filesystem::path(std::wstring(exe,size)).parent_path().parent_path();
        cst_profile::NativePaths wanted,actual;
        if(!cst_profile::isolated_directories(root,role,wanted))return false;
        for(std::size_t i=0;i<cst_profile::count;++i){
            if(!FS.path_exist(cst_profile::aliases[i]))return false;
            string_path resolved{};
            FS.update_path(resolved,cst_profile::aliases[i],"");
            actual[i]=std::filesystem::path(resolved);
        }
        return cst_profile::mounted_matches(actual,wanted);
    }catch(...){return false;}
#else
    return false;
#endif
}
bool cst_runtime_deactivate() {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(g_pGameLevel||GEnv.isDedicatedServer)return false;
    auto& runtime=cst_runtime::controller();
    auto& hook=cst_engine::hook;
    if(!runtime.deactivate(false,!hook.module&&!hook.tick&&!hook.stop))return false;
    cst_runtime::world_ready()=false;
    return cst_runtime::clear_connection_environment();
#else
    return false;
#endif
}
""")
edit(menu,'#include "cst_native_page.inc"','#include "../cst_runtime_win.hpp"\nbool cst_runtime_deactivate();\nbool cst_profile_verified();\nconst char* cst_boot_status();\n#include "cst_native_page.inc"')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_runtime_activation_test tests/cst_runtime_activation_test.cpp)\nadd_test(NAME runtime_activation COMMAND cst_runtime_activation_test)\n")
    f.write("\nadd_executable(cst_profile_switch_test tests/cst_profile_switch_test.cpp)\nadd_test(NAME profile_switch COMMAND cst_profile_switch_test)\n")
# Runtime filesystem integration: exercise the real locator implementation in
# a private index. Production aliases and the global FS are never rebound.
core=root.parent/"xrCore"
copyfile("ci/cst_profile_switch.hpp",core/"cst_profile_switch.hpp")
copyfile("ci/cst_locator_profile_lab.inc",core/"cst_locator_profile_lab.inc")
edit(core/"LocatorAPI.h",'    void rescan_path(pcstr full_path, bool bRecurse);',
    '''    static bool cst_profile_alias_lab();
    void rescan_path(pcstr full_path, bool bRecurse);''')
with (core/"LocatorAPI.cpp").open("a",encoding="utf-8") as f:
    f.write('\n#include "cst_locator_profile_lab.inc"\n')
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write("""
#include "xrCore/log.h"
void cst_filesystem_console(const char* args) {
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    if(args&&std::string(args)=="consumers"){
        const int log_state=cst_log_profile_state();
        Msg("[CST] Log consumer: %s",log_state==1?"current profile":log_state==0?"no active writer":"different or unresolved profile");
        return;
    }
    if(!args||std::string(args)!="run"){
        Msg("[CST] cst_fs_lab run : test private temporary locator aliases; consumers : inspect log ownership");return;
    }
    if(g_pGameLevel||GEnv.isDedicatedServer||cst_engine::hook.module||cst_engine::hook.tick||cst_engine::hook.stop){
        Msg("[CST] FS lab refused: leave the level and disconnect first");return;
    }
    const bool passed=CLocatorAPI::cst_profile_alias_lab();
    Msg("[CST] Runtime filesystem lab: %s",passed?"PASS":"FAIL");
#else
    Msg("[CST] Runtime filesystem lab is available only in Windows x64");
#endif
}
""")
con=root/"console_commands.cpp"
edit(con,'void cst_stash_console(const char* args);',
    '''void cst_filesystem_console(const char* args);
class CCC_CST_Filesystem final : public IConsole_Command {
public:
    explicit CCC_CST_Filesystem(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_filesystem_console(args);}
};
void cst_stash_console(const char* args);''')
edit(con,'    CMD1(CCC_CST_Stash,"cst_stash");',
    '''    CMD1(CCC_CST_Stash,"cst_stash");
    CMD1(CCC_CST_Filesystem,"cst_fs_lab");''')
# Report the existing log writer's destination; do not close or rotate it.
copyfile("ci/cst_profile_consumers.hpp",core/"cst_profile_consumers.hpp")
edit(core/"log.h",'void XRCORE_API FlushLog();',
    'void XRCORE_API FlushLog();\nint XRCORE_API cst_log_profile_state();')
with (core/"log.cpp").open("a",encoding="utf-8") as f:
    f.write("""
#include "cst_profile_consumers.hpp"
int XRCORE_API cst_log_profile_state(){
#if defined(XR_PLATFORM_WINDOWS)
    std::string filename;
    {
        ScopeLock scope{ &logCS };
        if(!LogWriter)return 0;
        filename=log_file_name;
    }
    string_path directory{};
    if(!FS.path_exist("$logs$")||!FS.update_path(directory,"$logs$","",false))return 2;
    return cst_consumers::log_matches(directory,filename)?1:2;
#else
    return 0;
#endif
}
""")
# Profile consumers: bind last-save name to its actual save directory.
# Do not remount production aliases or replay settings inside a live engine.
copyfile("ci/cst_profile_consumers.hpp",root/"cst_profile_consumers.hpp")
copyfile("ci/cst_save_consumer.inc",root/"cst_save_consumer.inc")
copyfile("ci/cst_profile_consumers.hpp","src/cst_profile_consumers.hpp")
copyfile("ci/cst_profile_consumers_test.cpp","tests/cst_profile_consumers_test.cpp")
edit(con,'string_path g_last_saved_game;',
    'string_path g_last_saved_game;\n#include "cst_save_consumer.inc"')
edit(con,'class CCC_LoadLastSave : public IConsole_Command\n{\npublic:\n    CCC_LoadLastSave(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; }\n    virtual void Execute(LPCSTR args)\n    {',
    '''class CCC_LoadLastSave : public IConsole_Command
{
public:
    CCC_LoadLastSave(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; }
    virtual void Execute(LPCSTR args)
    {
        cst_reconcile_last_save();''')
edit(con,'            xr_strcpy(g_last_saved_game, saved_game);',
    '            xr_strcpy(g_last_saved_game, saved_game);\n            cst_remember_last_save();')
edit(con,'    virtual void Save(IWriter* F)\n    {\n        if (!*g_last_saved_game)',
    '    virtual void Save(IWriter* F)\n    {\n        cst_reconcile_last_save();\n        if (!*g_last_saved_game)')
storage=root/"alife_storage_manager.cpp"
edit(storage,'extern string_path g_last_saved_game;',
    'extern string_path g_last_saved_game;\nvoid cst_remember_last_save();')
edit(storage,'    xr_strcpy(g_last_saved_game, save_name);',
    '    xr_strcpy(g_last_saved_game, save_name);\n    cst_remember_last_save();',count=2)
edit(menu,'extern string_path g_last_saved_game;',
    'extern string_path g_last_saved_game;\nvoid cst_reconcile_last_save();')
edit(menu,'        if (!*g_last_saved_game || !CSavedGameWrapper::valid_saved_game(g_last_saved_game))',
    '        cst_reconcile_last_save();\n        if (!*g_last_saved_game || !CSavedGameWrapper::valid_saved_game(g_last_saved_game))')
# A file removed since indexing must not crash the save-menu validation.
wrapper=root/"saved_game_wrapper.cpp"
edit(wrapper,'    IReader* stream = FS.r_open(file_name);\n    bool result = valid_saved_game(*stream);',
    '    IReader* stream = FS.r_open(file_name);\n    if (!stream)\n        return false;\n    bool result = valid_saved_game(*stream);')
# Default config serialization must not copy still-live values to a new mount.
engine=root.parent/"xrEngine"
copyfile("ci/cst_profile_consumers.hpp",engine/"cst_profile_consumers.hpp")
copyfile("ci/cst_settings_consumer.inc",engine/"cst_settings_consumer.inc")
edit(engine/"xr_ioc_cmd.cpp",'class CCC_SaveCFG : public IConsole_Command',
    '#include "cst_settings_consumer.inc"\nclass CCC_SaveCFG : public IConsole_Command')
edit(engine/"xr_ioc_cmd.cpp",'        xr_strcpy(cfg_full_name, (xr_strlen(args) > 0) ? args : Console->ConfigFile);',
    '''        if (!xr_strlen(args) && !cst_default_config_write_allowed())
            return;
        xr_strcpy(cfg_full_name, (xr_strlen(args) > 0) ? args : Console->ConfigFile);''')
edit(engine/"x_ray.cpp",'void execUserScript()\n{\n    ZoneScoped;',
    '''void cst_capture_settings_owner();
void execUserScript()
{
    ZoneScoped;
    cst_capture_settings_owner();''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_profile_consumers_test tests/cst_profile_consumers_test.cpp)\nadd_test(NAME profile_consumers COMMAND cst_profile_consumers_test)\n")
# Automatic campaign loading: expose a read-only, ticket-bound boot plan.
copyfile("ci/cst_campaign_boot.hpp","src/cst_campaign_boot.hpp")
copyfile("ci/cst_boot_transfer_win.hpp","src/cst_boot_transfer_win.hpp")
copyfile("ci/cst_campaign_boot.hpp",root/"cst_campaign_boot.hpp")
copyfile("ci/cst_checkpoint.hpp",root/"cst_checkpoint.hpp")
copyfile("ci/cst_campaign_boot_test.cpp","tests/cst_campaign_boot_test.cpp")
edit(server,'#include "cst_world_archive.hpp"','#include "cst_world_archive.hpp"\n#include "cst_campaign_boot.hpp"')
edit(server,'access_verb=="PRETICKET"||access_verb=="PREABORT"',
    'access_verb=="PRETICKET"||access_verb=="PREPLAN"||access_verb=="PREGET"||access_verb=="PREWAIT"||access_verb=="PRESEAL"||access_verb=="PREABORT"',count=2)
edit(server,'                        reply=cst_pre_room.request(pre.id,line);',
    '''                        if(access_verb=="PREWAIT"||access_verb=="PRESEAL"){
                            std::string ticket,extra;
                            if(!(access_request>>ticket)||(access_request>>extra)||!cst_pre::ticket_ok(ticket)||
                               !world.campaign.enabled()||world.disk.fault)reply="ERR first_start_wait";
                            else if(access_verb=="PREWAIT"){
                                reply=cst_pre_room.wait_first(pre.id,pre.name,ticket)?"OK WAIT":"ERR first_start_wait";
                            }else{
                                reply=!world.checkpoint.published.empty()&&cst_pre_room.seal_first(pre.id,pre.name,ticket)?"OK SEAL":"ERR first_start_wait";
                            }
                        }else if(access_verb=="PREPLAN"){
                            std::string ticket,extra;
                            if(!(access_request>>ticket)||(access_request>>extra)||!cst_pre::ticket_ok(ticket)||
                               !cst_pre_room.authorize_transfer(pre.id,pre.name,ticket)||
                               !world.campaign.enabled()||world.disk.fault)reply="ERR campaign_plan";
                            else{
                                const auto& save=world.checkpoint;
                                cst_boot::Plan plan;
                                plan.campaign=world.campaign.meta().campaign;
                                if(!save.published.empty()){
                                    plan.revision=save.revision;plan.size=save.published.size();
                                    plan.sum=cst_boot::checksum(save.published);
                                }
                                reply=cst_boot::encode(plan);
                                if(reply.empty())reply="ERR campaign_plan";
                            }
                        }else if(access_verb=="PREGET"){
                            std::string ticket,revision,offset,extra;
                            uint64_t rev=0,pos=0;
                            const auto& save=world.checkpoint;
                            if(!(access_request>>ticket>>revision>>offset)||(access_request>>extra)||
                               !cst_pre::ticket_ok(ticket)||!cst_pre_room.authorize_transfer(pre.id,pre.name,ticket)||
                               !world.campaign.enabled()||world.disk.fault||
                               !cst_boot::number(revision,rev)||!cst_boot::number(offset,pos)||
                               !rev||rev!=save.revision||pos>=save.published.size())
                                reply="ERR campaign_chunk";
                            else reply=cst_boot::chunk_reply(save.published,static_cast<std::size_t>(pos));
                        }else reply=cst_pre_room.request(pre.id,line);''')
edit(gui,'#include "cst_pre_helper.inc"','#include "cst_campaign_boot.hpp"\n#include "cst_boot_transfer_win.hpp"\n#include "cst_pre_helper.inc"')
worker=Path("src/cst_launcher.cpp")
edit(worker,'#include "cst_profile_fs.hpp"','#include "cst_profile_fs.hpp"\n#include "cst_boot_transfer_win.hpp"')
edit(worker,'        if(stage.active&&!supervised)throw std::runtime_error("Native stage requires a supervised isolated profile");',
    '''        if(stage.active&&!supervised)throw std::runtime_error("Native stage requires a supervised isolated profile");
        if(!stage.active){SetEnvironmentVariableW(L"CST_BOOT_PLAN",nullptr);SetEnvironmentVariableW(L"CST_BOOT_NEW",nullptr);}
        SetEnvironmentVariableW(L"CST_BOOT_FILE",nullptr);''')
edit(worker,'        if(!stage.wait()){',r"""        if(stage.active){
            wchar_t raw[128]={},source[32768]={};
            const DWORD n=GetEnvironmentVariableW(L"CST_BOOT_PLAN",raw,128);
            const DWORD m=GetEnvironmentVariableW(L"CST_BOOT_SPOOL",source,32768);
            wchar_t new_marker[4]={};
            const DWORD fresh=GetEnvironmentVariableW(L"CST_BOOT_NEW",new_marker,4);
            if(fresh>=4)throw std::runtime_error("Invalid new campaign marker");
            SetEnvironmentVariableW(L"CST_BOOT_SPOOL",nullptr);
            if(n){
                cst_boot::Plan plan;
                if(n>=128||!cst_boot::decode(std::string(raw,raw+n),plan))
                    throw std::runtime_error("Invalid campaign boot plan");
                const auto action=cst_boot::start_action(plan,std::string(new_marker,new_marker+fresh),host);
                if(action==cst_boot::StartAction::Refuse)throw std::runtime_error("Invalid campaign startup action");
                if(plan.revision){
                    cst_profile::NativePaths paths;
                    std::string name;
                    const auto checked_role=host?cst_profile::Role::LanHost:cst_profile::Role::LanGuest;
                    if(!m||m>=32768||!cst_profile::isolated_directories(root,checked_role,paths)||
                       !cst_boot::install(paths[1],plan,std::filesystem::path(source),name))
                        throw std::runtime_error("Checkpoint installation failed");
                    const std::wstring selected(name.begin(),name.end());
                    setvar(L"CST_BOOT_FILE",selected.c_str());
                }else if(m)throw std::runtime_error("Unexpected checkpoint payload");
            }else if(m||fresh)throw std::runtime_error("Missing campaign boot plan");
        }else SetEnvironmentVariableW(L"CST_BOOT_SPOOL",nullptr);
        if(!stage.wait()){""")
copyfile("ci/cst_campaign_boot_engine.inc",root/"cst_campaign_boot_engine.inc")
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('\n#include "cst_campaign_boot_engine.inc"\n')
main_menu=root/"MainMenu.cpp"
edit(main_menu,'void CMainMenu::OnFrame()\n{',
    'bool cst_boot_cached_checkpoint();\nvoid CMainMenu::OnFrame()\n{')
edit(main_menu,'    CDialogHolder::OnFrame();',
    '''    CDialogHolder::OnFrame();
    if(IsActive()&&!g_pGameLevel&&m_NeedErrDialog==ErrNoError&&
        !m_Flags.test(flNeedUIRestart)&&cst_boot_cached_checkpoint())return;''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_campaign_boot_test tests/cst_campaign_boot_test.cpp)\nadd_test(NAME campaign_boot COMMAND cst_campaign_boot_test)\n")
# Native panel uses the pinned engine's existing CUIWindow/CUIStatic APIs.
# Keep the original menu and its resource layout intact when the panel closes.
copyfile("ci/cst_native_panel.inc",root/"ui/cst_native_panel.inc")
edit(header,'    xr_vector<CUIStatic*> m_cst_buttons;',
    '''    xr_vector<CUIStatic*> m_cst_buttons;
    CUIWindow* m_cst_panel=nullptr;
    CUIStatic *m_cst_backdrop=nullptr,*m_cst_header_bg=nullptr,*m_cst_detail_bg=nullptr,
        *m_cst_title=nullptr,*m_cst_subtitle=nullptr,*m_cst_footer=nullptr;
    CUIStatic* m_cst_cards[8]{};
    CUIStatic* m_cst_details[6]{};
    Fvector2 m_cst_panel_available{},m_cst_old_pos{},m_cst_old_size{},m_cst_old_mag{},m_cst_old_row_size{};
    EWindowAlignment m_cst_old_alignment{};
    u32 m_cst_old_row_color=0;
    bool m_cst_old_view_shown=false,m_cst_old_view_enabled=false;
    bool m_cst_old_shniaga_shown=false,m_cst_old_shniaga_enabled=false;
    bool CstPanelOpen();
    void CstPanelClose();
    void CstPanelLayout();
    void CstPanelRefresh();
    bool CstPanelMouse(EUIMessages action);''')
edit(menu,'CUIMMShniaga::~CUIMMShniaga()\n{',
    '''CUIMMShniaga::~CUIMMShniaga()
{
#ifdef _WIN32
    CstPanelClose();
#endif''')
for page in ("ShowMain","ShowNewGame","ShowNetworkGame"):
    edit(menu,f'void CUIMMShniaga::{page}()\n{{',
        f'''void CUIMMShniaga::{page}()
{{
#ifdef _WIN32
    CstPanelClose();
#endif''')
edit(menu,'void CUIMMShniaga::SelectBtn(int btn)\n{',
    '''void CUIMMShniaga::SelectBtn(int btn)
{
#ifdef _WIN32
    if(m_page==epi_cst&&m_cst_panel){
        if(btn<0||static_cast<std::size_t>(btn)>=m_cst_rows.size())return;
        m_selected=m_cst_buttons[btn];m_selected_btn=btn;CstPanelRefresh();return;
    }
#endif''')
edit(menu,'    CstPoll();',
    '''    CstPoll();
    if(m_page==epi_cst&&m_cst_panel){
        m_sound->music_Update();CUIWindow::Update();return;
    }''')
edit(menu,'bool CUIMMShniaga::OnMouseAction(float x, float y, EUIMessages mouse_action)\n{',
    '''bool CUIMMShniaga::OnMouseAction(float x, float y, EUIMessages mouse_action)
{
#ifdef _WIN32
    if(CstPanelMouse(mouse_action))return true;
#endif''')
edit(menu,'#include "cst_pre_menu.inc"',
    '#include "cst_pre_menu.inc"\n#include "cst_native_panel.inc"')
print("CST 0.64.8 World Persistence overlay applied")
