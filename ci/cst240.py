"""CST 0.24.0: session epoch guards, bounded cache, pause transfer lifecycle."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
menu=root/"MainMenu.cpp"
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_native_ui_240.hpp",dst/"cst_native_ui.hpp")
copyfile("ci/cst_netopt_240.hpp","src/cst_netopt.hpp")
copyfile("ci/native_ui_240_test.cpp","tests/native_ui_test.cpp")
copyfile("ci/netopt_240_test.cpp","tests/netopt_test.cpp")
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_ui_roster(char* output,unsigned capacity,unsigned long long* epoch);
CST_API int cst_ui_fetch(unsigned long long epoch,const char* path);
CST_API int cst_ui_ready(unsigned long long epoch,int ready);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write("\n"+Path("ci/cst_ui_stability.inc").read_text(encoding="utf-8"))
# Clear the output on ordinary absence; a failed read must never look live.
# Guard direct checkpoint requests across map unload as well.
edit("src/cst_checkpoint_api.inc",'if (stop || !current_self || !current_host || checkpoint.pending ||',
    'if (stop || hide_pending || !current_self || !current_host || checkpoint.pending ||')
# The menu reads its roster and generation atomically. New exports are
# optional at runtime; old DLLs show unavailable, not an unsafe fallback.
edit(hook,'    cst_native_ui::Panel native_panel;', '''    using NativeRoster=int(*)(char*,unsigned,unsigned long long*);
    using NativeFetch=int(*)(unsigned long long,const char*);
    using NativeReady=int(*)(unsigned long long,int);
    NativeRoster native_roster=nullptr;
    NativeFetch native_fetch=nullptr;
    NativeReady native_ready=nullptr;
    bool native_ready_pending=false;
    unsigned long long native_ready_epoch=0;
    cst_native_ui::Panel native_panel;''')
edit(hook,'if(!c.configured||!world_role||!world_role()||!party_read)return c;',
    'if(!c.configured||!native_roster)return c;')
edit(hook,'if(party_read(buf,sizeof(buf))<=0||!cst_party::parse(buf,roster))return c;',
    'if(native_roster(buf,sizeof(buf),&c.epoch)<=0||!cst_party::parse(buf,roster))return c;')
edit(hook,'''            story_console(action==cst_native_ui::Action::Ready?"ready":"unready");
            native_notice="Readiness handler called; verify status in game.";''',
    '''            if(native_ready&&native_ready(c.epoch,action==cst_native_ui::Action::Ready?1:0)){
                native_ready_pending=true;native_ready_epoch=c.epoch;
                native_notice="Readiness queued; awaiting server.";
            }else native_notice="Readiness unavailable or another request pending.";''')
edit(hook,'''            campaign_command("fetch");
            native_notice="Fetch handler called; check transfer status.";''',
    '''            string_path path;
            FS.update_path(path,"$game_saves$","");
            if(native_fetch&&native_fetch(c.epoch,path)){
                watching_checkpoint=true;native_notice="Fetch queued; check transfer status.";
            }else native_notice="Fetch rejected: session changed or transfer pending.";''')
edit(hook,'    void native_close(){native_panel.close();native_notice.clear();}',
    '''    void native_close(){native_panel.close();native_notice.clear();}
    void native_frame(){
        // The game-level frame can be suspended while the original menu is open.
        // Complete the save rescan on the main thread, never the network thread.
        if(watching_checkpoint)checkpoint_frame();
        if(!native_ready_pending)return;
        cst_party::Snapshot roster;
        const auto c=native_context(roster);
        if(!c.connected||c.epoch!=native_ready_epoch){
            native_ready_pending=false;native_notice="Session changed; readiness not confirmed.";return;
        }
        char result[256]{};
        if(story_status&&story_status(result,sizeof(result))>0){
            native_ready_pending=false;native_notice=std::string("Server: ")+result;
        }
    }''')
edit(hook,'net_stats=nullptr;party_read=nullptr;reset_party_view();',
    'native_roster=nullptr;native_fetch=nullptr;native_ready=nullptr;native_ready_pending=false;native_close();net_stats=nullptr;party_read=nullptr;reset_party_view();')
edit(hook,'        net_stats=reinterpret_cast<Status>(GetProcAddress(module,"cst_net_stats"));',
    '''        native_roster=reinterpret_cast<NativeRoster>(GetProcAddress(module,"cst_ui_roster"));
        native_fetch=reinterpret_cast<NativeFetch>(GetProcAddress(module,"cst_ui_fetch"));
        native_ready=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_ui_ready"));
        net_stats=reinterpret_cast<Status>(GetProcAddress(module,"cst_net_stats"));''')
edit(hook,'void reset_party_view(){party_view={};party_lines.clear();next_party={};}',
    'void reset_party_view(){native_panel.cancel();party_view={};party_lines.clear();next_party={};}')
edit(hook,'    void before_quick_load() {','    void before_quick_load() {\n        native_close();native_ready_pending=false;')
# Ensure the menu does not claim that a missing host is the guest's role.
edit(hook,'row(c.connected?(c.self==c.host?"Online | HOST":"Online | GUEST"):',
    'row(c.connected?(!c.host?"Online | Waiting for host":c.self==c.host?"Online | HOST":"Online | GUEST"):')
edit(hook,'row("CLEAR SKY TOGETHER 0.23.0",','row("CLEAR SKY TOGETHER 0.24.0",')
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
void cst_native_menu_frame(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.native_frame();
#endif
}
''')
edit(menu,'void CMainMenu::OnFrame()\n{','void cst_native_menu_frame();\nvoid CMainMenu::OnFrame()\n{')
edit(menu,'    CDialogHolder::OnFrame();','    CDialogHolder::OnFrame();\n    if(IsActive()&&!m_Flags.test(flGameSaveScreenshot))cst_native_menu_frame();')
edit(hook,"[CST 0.23.0] frame hook active:","[CST 0.24.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.23.0","0.24.0")
old=Path("ci-runtime/CST_0.23.0_README.txt")
new=old.with_name("CST_0.24.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.23.0 - Native Interface","0.24.0 - Stability Update",1)+"""

Stability Update: UI roster and generation are captured together under
the bridge mutex. A reconnect, host change or local unload invalidates
the confirmation even when IDs are reused. UI checkpoint and readiness
requests validate that generation again while queueing. Readiness is
built from the fresh bridge journal, not the last rendered HUD.
The original server validates the revision. No automatic retries of
mutation commands. The main menu frame consumes pending transfer results
and rescans received saves on the game thread while the level is paused.
Direct checkpoint requests reject unload in progress.
Server snapshot cache keeps at most 1 MiB per command baseline, six
baselines per socket; larger valid replies are transmitted in full.
Invalidation releases baseline storage. Legacy NETCAPS 1 clients and
servers remain supported; the client can still decode a legacy large
baseline. This is a payload limit, not a whole-process RAM limit.
Experimental synchronization is not certified stable. Windows build and
long-duration two-PC tests remain pending. See STABILITY_TEST_PLAN.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.23.0","0.24.0")+
    "\n0.24.0: проверка поколения сессии, защита от устаревших подтверждений, "
    "обработка завершения передачи в паузе, ограничение серверного кэша. "
    "Полная сборка и длительные игровые тесты ещё не проведены.\n",encoding="utf-8")
copyfile("ci/STABILITY_TEST_PLAN.md","ci-runtime/STABILITY_TEST_PLAN.md")
print("CST 0.24.0 Stability Update overlay applied")
