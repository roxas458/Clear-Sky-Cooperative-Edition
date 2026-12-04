"""CST 0.60.0: pre-level control plane and native lobby."""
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
copyfile("ci/cst_local_service.hpp","src/cst_local_service.hpp")
copyfile("ci/cst_transition_gate.hpp","src/cst_transition_gate.hpp")
copyfile("ci/cst_profile_switch.hpp","src/cst_profile_switch.hpp")
copyfile("ci/cst_profile_fs.hpp","src/cst_profile_fs.hpp")
copyfile("ci/cst_pre_session.hpp","src/cst_pre_session.hpp")
copyfile("ci/cst_pre_session.hpp",root/"ui/cst_pre_session.hpp")
copyfile("ci/cst_pre_helper.inc","src/cst_pre_helper.inc")
copyfile("ci/cst_pre_menu.inc",root/"ui/cst_pre_menu.inc")
copyfile("ci/pre_session_test.cpp","tests/pre_session_test.cpp")
copyfile("ci/native_transition_fixture.cpp","tests/native_transition_fixture.cpp")
edit(server,'static cst_admin::Gate cst_access;',
    '''static cst_admin::Gate cst_access;
#include "cst_pre_session.hpp"
#include "cst_local_service.hpp"
static cst_pre::Room cst_pre_room;''')
edit(server,'            if(named_campaign)world.campaign.attach(world.disk,campaign_id,designated_host,campaign_slots);',
    '''            if(named_campaign){
                world.campaign.attach(world.disk,campaign_id,designated_host,campaign_slots);
                cst_pre_room.configure(designated_host,campaign_slots);
            }''')
edit(server,'    cst_lab::Connection lab_connection(cst_replication_lab);',
    '    cst_lab::Connection lab_connection(cst_replication_lab);\n    cst_pre::Connection pre(cst_pre_room);')
edit(server,'            }else if(id&&cst_access.denied(id)){',
    '''            }else if(pre.id||access_verb=="PREJOIN"||access_verb=="PREREAD"||access_verb=="PREREADY"||access_verb=="PRESTART"||access_verb=="PREENTER"||access_verb=="PREABORT"){
                if(id||!pre.allow()||line.size()>256){reply="ERR pre_connection";}
                else if(access_verb=="PREJOIN"){
                    std::string name,extra;
                    if(pre.id||!(access_request>>name)||(access_request>>extra)||!cst_access.permits(verified_name,name))
                        reply="ERR access_denied";
                    else{
                        std::lock_guard<std::mutex> lock(world.mutex);
                        if(!world.campaign.enabled()||world.disk.fault||!world.players.empty())
                            reply="ERR pre_unavailable";
                        else{
                            reply=cst_pre_room.join(pre.id,name);
                            if(pre.id)pre.name=name;
                        }
                    }
                }else if(pre.id&&(access_verb=="PREREAD"||access_verb=="PREREADY"||access_verb=="PRESTART"||access_verb=="PREENTER"||access_verb=="PREABORT")){
                    if(!cst_access.permits(verified_name,pre.name)){reply="ERR access_revoked";disconnect_after_reply=true;}
                    else reply=cst_pre_room.request(pre.id,line);
                }else reply="ERR pre_connection";
            }else if(id&&cst_access.denied(id)){''')
# Native workers hold the isolated profile until the original engine exits.
worker=Path("src/cst_launcher.cpp")
edit(worker,'#include <sstream>','#include <sstream>\n#include "cst_transition_gate.hpp"\n#include "cst_profile_fs.hpp"')
edit(worker,'        fs::create_directories(lock_dir);',
    '''        if(GetEnvironmentVariableW(L"CST_NATIVE_STAGE",nullptr,0)){
            if(!isolated_lan||single)throw std::runtime_error("Invalid staged profile");
            const auto checked_role=host?cst_profile::Role::LanHost:cst_profile::Role::LanGuest;
            if(!cst_profile::preflight_layout(root,checked_role)||
               !cst_profile::isolated_ltx(profile_config(read(root/L"fsgame.ltx"),cst_profile::name(checked_role)),checked_role))
                throw std::runtime_error("Unsafe staged profile layout");
        }
        fs::create_directories(lock_dir);''')
edit(worker,'        if(prepare) return 0;', r"""        if(prepare) return 0;
        cst_transition::WorkerGate stage;
        if(!stage.open()||(stage.active&&(!isolated_lan||single)))
            throw std::runtime_error("Invalid native transition reservation");
        wchar_t native_marker[2]={};
        const bool supervised=isolated_lan&&!single&&
            GetEnvironmentVariableW(L"CST_NATIVE_TRANSITION",native_marker,2)==1&&native_marker[0]==L'1';
        if(stage.active&&!supervised)throw std::runtime_error("Native stage requires a supervised isolated profile");
        std::wstring return_name;
        if(supervised)return_name=L"Local\\CST.Return."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
        Handle return_event(supervised?CreateEventW(nullptr,TRUE,FALSE,return_name.c_str()):nullptr);
        if(supervised&&(!return_event.value||GetLastError()==ERROR_ALREADY_EXISTS))
            throw std::runtime_error("Cannot initialize native return event");
        SetEnvironmentVariableW(L"CST_NATIVE_RETURN_EVENT",nullptr);
        if(supervised)setvar(L"CST_NATIVE_RETURN_EVENT",return_name.c_str());
        SetEnvironmentVariableW(L"CST_RUNTIME_PROFILE",nullptr);
        SetEnvironmentVariableW(L"CST_RUNTIME_MANAGED",nullptr);
        if(stage.active){
            const auto checked_role=host?cst_profile::Role::LanHost:cst_profile::Role::LanGuest;
            const auto config_file=root/(std::wstring(L"cst_")+profile_role+L".ltx");
            if(!cst_profile::isolated_ltx(read(config_file),checked_role))
                throw std::runtime_error("Unsafe isolated profile aliases");
            cst_profile::NativePaths checked_paths;
            if(!cst_profile::isolated_directories(root,checked_role,checked_paths))
                throw std::runtime_error("Unsafe or missing isolated profile directories");
            setvar(L"CST_RUNTIME_PROFILE",profile_role.c_str());
            setvar(L"CST_RUNTIME_MANAGED",L"1");
        }""")
edit(worker,'        return static_cast<int>(code);',r"""        if(supervised&&code==0&&WaitForSingleObject(return_event.value,0)==WAIT_OBJECT_0){
            // The previous engine has fully exited. A new single-player worker
            // acquires the normal-profile lock and scrubs inherited CST_ variables.
            CloseHandle(lock.value);lock.value=INVALID_HANDLE_VALUE;
            const auto next=root/L"bin"/L"cst_launcher.exe";
            auto command=L"\""+next.wstring()+L"\" --single";
            STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
            if(!CreateProcessW(next.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)){
                std::cerr<<"[CST] Return to main menu failed"<<std::endl;return 1;
            }
            Handle child(pi.hProcess),child_thread(pi.hThread);
            if(WaitForSingleObject(child.value,INFINITE)!=WAIT_OBJECT_0)return 1;
            DWORD result=1;if(!GetExitCodeProcess(child.value,&result))return 1;
            if(result)std::cerr<<"[CST] Original-profile worker exited with code "<<result<<std::endl;
            return static_cast<int>(result);
        }
        return static_cast<int>(code);""")
# Reserve the target profile and finish environment preparation before
# the visible menu can commit to quitting. No engine starts on cancellation.
edit(worker,'        STARTUPINFOW startup{}; startup.cb=sizeof(startup);',
    '''        if(!stage.wait()){
            std::cerr<<"[CST] Native transition failed: wait result "<<stage.wait_result\n                     <<" (0=cancelled, 258=timeout, 4294967295=wait failed)"<<std::endl;return 1;
        }
        STARTUPINFOW startup{}; startup.cb=sizeof(startup);''')
# Managed native servers alone poll local stop requests at the accept boundary.
edit(server,'        for(;;) {\n            Sock fd=accept(listener.fd,nullptr,nullptr);',
    '''#ifdef _WIN32
        cst_local_service::Control local_service;
        cst_local_service::IdleShutdown idle_shutdown;
        if(named_campaign&&cst_local_service::managed()&&!local_service.start(std::filesystem::current_path()))
            throw std::runtime_error("Cannot initialize native local server control");
#endif
        for(;;) {
#ifdef _WIN32
            if(local_service.enabled){
                {
                    std::lock_guard<std::mutex> lock(world.mutex);
                    const bool playing=!world.players.empty();
                    const bool idle=connections.load()==0&&world.players.empty()&&cst_pre_room.idle();
                    if(idle_shutdown.poll(playing,idle)){
                        std::cout<<"Native local server stopped automatically (all players left)"<<std::endl;
                        return 0;
                    }
                }
                if(local_service.requested()){
                    if(connections.load()!=0){local_service.refuse();continue;}
                    std::lock_guard<std::mutex> lock(world.mutex);
                    if(connections.load()==0&&world.players.empty()&&cst_pre_room.idle()){
                        std::cout<<"Native local server stopped (idle)"<<std::endl;
                        local_service.approve();
                        return 0;
                    }
                    local_service.refuse();
                }
                fd_set readable;FD_ZERO(&readable);FD_SET(listener.fd,&readable);
                timeval timeout{0,200000};
                const int ready=select(0,&readable,nullptr,nullptr,&timeout);
                if(ready==0)continue;
                if(ready==SOCKET_ERROR)throw std::runtime_error("Native listener select failed");
            }
#endif
            Sock fd=accept(listener.fd,nullptr,nullptr);''')
edit(gui,'#include "cst_browser_win.hpp"','#include "cst_browser_win.hpp"\n#include "cst_pre_session.hpp"\n#include "cst_local_service.hpp"\n#include "cst_transition_gate.hpp"\n#include <cstdlib>')
edit(gui,'#include "cst_native_probe.inc"','#include "cst_native_probe.inc"\n#include "cst_pre_helper.inc"')
edit(gui,'    if(argc>=2&&std::wstring(argv[1])==L"--native-probe"){',
    '''    if(argc==2&&std::wstring(argv[1])==L"--native-stop"){
        int result=14;try{result=cst_local_service::stop(root);}catch(...){}
        LocalFree(argv);return result;
    }
    if(argc>=2&&std::wstring(argv[1])==L"--native-room"){
        int result=1;try{result=native_room(argc,argv);}catch(...){pre_output("ERR room_failed");}
        LocalFree(argv);return result;
    }
    if(argc>=2&&std::wstring(argv[1])==L"--native-probe"){''')
edit(header,'#include "cst_native_model.hpp"','#include "cst_native_model.hpp"\n#include "cst_pre_session.hpp"')
edit(header,'    void CstPollProbe();',
    '''    void CstPollProbe();
    void* m_cst_room=nullptr;
    void* m_cst_room_in=nullptr;
    void* m_cst_room_out=nullptr;
    unsigned long long m_cst_room_seen=0;
    bool m_cst_room_pending=false;
    std::string m_cst_room_buffer,m_cst_room_message;
    cst_pre::View m_cst_room_view;
    void CstRoomStop();
    void CstRoomBegin(const std::string& args);
    void CstRoomSend(const char* op);
    void CstRoomPoll();''')
edit(menu,'    CstStopProbe();','    CstRoomStop();\n    CstStopProbe();',2)
edit(menu,'#include "cst_native_page.inc"','#include "cst_native_page.inc"\n#include "cst_pre_menu.inc"')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_pre_session_test tests/pre_session_test.cpp)\nadd_test(NAME pre_session COMMAND cst_pre_session_test)\n")
    f.write("\nif(WIN32)\n  add_executable(cst_transition_fixture tests/native_transition_fixture.cpp)\nendif()\n")
edit("src/cst_server_browser.hpp",'version="0.50.3"','version="0.60.0"')
edit("src/cst_coop_menu.cpp","0.50.3","0.60.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.50.3",','row("CLEAR SKY TOGETHER 0.60.0",')
edit(hook,"[CST 0.50.3] frame hook active:","[CST 0.60.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.50.3","0.60.0")
old=Path("ci-runtime/CST_0.50.3_README.txt")
new=old.with_name("CST_0.60.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.50.3 - Cooperative Lobby","0.60.0 - Next Generation Cooperative",1)+"""

Next Generation Cooperative: separate named-campaign pre-level control
room with explicit ready/start/enter, bounded private IPC and a native
main-menu lobby. Existing joined gameplay transport stays independent.
Restart into isolated profiles remains necessary. See NEXT_GENERATION_060.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.50.3","0.60.0")+
    "\n0.60.0: предстартовое лобби в главном меню; независимое управляющее соединение, готовность и переход к игре.\n",encoding="utf-8")
copyfile("ci/NEXT_GENERATION_060.md","ci-runtime/NEXT_GENERATION_060.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.60.0 Next Generation Cooperative overlay applied")
