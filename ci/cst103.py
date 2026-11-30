"""Apply the 0.10.3 incremental patch after the verified 0.10.2 workflow step."""
from pathlib import Path
import shutil

def edit(path, replacements):
    p=Path(path)
    s=p.read_text(encoding="utf-8")
    for old,new,count in replacements:
        if s.count(old)!=count:
            raise RuntimeError(f"{path}: expected {count} anchors, got {s.count(old)}: {old[:90]}")
        s=s.replace(old,new)
    p.write_text(s,encoding="utf-8")

edit("src/server.cpp",[("Clear Sky Together 0.10.2 |","Clear Sky Together 0.10.3 |",1)])
edit("CMakeLists.txt",[("VERSION 0.10.2","VERSION 0.10.3",1)])
shutil.copyfile("ci/cst_launcher.cpp","src/cst_launcher.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nif(WIN32)\n  add_executable(cst_launcher src/cst_launcher.cpp)\n  add_test(NAME launcher_profile_selftest COMMAND cst_launcher --self-test)\nendif()\n")

hook="upstream/src/xrGame/cst_engine_hook.hpp"
edit(hook,[
    ('#include <map>','#include <map>\n#include <algorithm>',1),
    ('[CST 0.10.2] frame hook active:','[CST 0.10.3] frame hook active:',1),
    ('    std::map<unsigned,std::unique_ptr<Proxy>> proxies;\n',
     '''    std::map<unsigned,std::unique_ptr<Proxy>> proxies;
    std::map<unsigned,unsigned> player_failed;
    std::string player_map;
    void clear_players() { proxies.clear(); player_failed.clear(); player_map.clear(); }
''',1),
    ('proxies.clear(); clear_npc();','clear_players(); clear_npc();',4),
    ('        if(visuals && actor->GetRenderData().visual && actor->GetSpatialData().space) {',
     '''        if(player_map!=map.c_str()) { clear_players(); player_map=map.c_str(); }
        if(visuals && actor->GetSpatialData().space) {
            for(auto it=player_failed.begin();it!=player_failed.end();) {
                bool present=false;
                for(int i=0;i<count;++i) if(peers[i].id==it->first && peers[i].outfit==it->second) present=true;
                if(!present) it=player_failed.erase(it); else ++it;
            }''',1),
    ('''                auto& proxy=proxies[peers[i].id];
                if(proxy && proxy->outfit!=peers[i].outfit) proxy.reset();
                if(!proxy && peers[i].outfit<profiles.size()) proxy.reset(new Proxy(*actor->GetSpatialData().space,actor->GetRenderData().visual,profiles[peers[i].outfit],peers[i].outfit,animate));
                if(!proxy) continue;
                proxy->move(peers[i]);''',
     '''                const auto& peer=peers[i];
                auto failed=player_failed.find(peer.id);
                if(failed!=player_failed.end() && failed->second==peer.outfit) continue;
                auto& proxy=proxies[peer.id];
                if(proxy && proxy->outfit!=peer.outfit) proxy.reset();
                const bool fresh=!proxy;
                if(!proxy && peer.outfit<profiles.size()) proxy.reset(new Proxy(*actor->GetSpatialData().space,actor->GetRenderData().visual,profiles[peer.outfit],peer.outfit,animate));
                if(proxy) proxy->move(peer);
                if(!proxy || !proxy->ready()) {
                    Msg("[CST] player proxy unavailable: id=%u name=%s outfit=%u",peer.id,peer.name,peer.outfit);
                    player_failed[peer.id]=peer.outfit;
                    proxies.erase(peer.id);
                    continue;
                }
                if(fresh) Msg("[CST] player proxy ready: id=%u name=%s outfit=%u",peer.id,peer.name,peer.outfit);''',1),
    ('''        } else proxies.clear();
        if(now>=next_log) {''',
     '''        } else { proxies.clear(); player_failed.clear(); }
        const unsigned ready_models=static_cast<unsigned>(std::count_if(proxies.begin(),proxies.end(),[](const auto& entry){return entry.second && entry.second->ready();}));
        if(now>=next_log) {''',1),
    ('Msg("[CST] remote players on map: %d; visual preview: %d",count,visuals?1:0);',
     'Msg("[CST] remote players on map: %d; visual preview: %d; ready models: %u",count,visuals?1:0,ready_models);',1),
    ('if(state.rfind("STATE ",0)==0) hud_text="CST | Online | other players on map: "+std::to_string(count);',
     'if(state.rfind("STATE ",0)==0) { hud_text="CST | Online | other players on map: "+std::to_string(count); if(visuals) hud_text+=" | models: "+std::to_string(ready_models); }',1),
])

runtime=Path("ci-runtime")
def cmd(name, lines):
    (runtime/name).write_bytes(("\r\n".join(lines)+"\r\n").encode("ascii"))

def launch(name,role,flags="",passthrough=False):
    suffix=' "%~1" "%~2"' if passthrough else ""
    if flags: suffix+=" "+flags
    cmd(name,["@echo off","setlocal",'cd /d "%~dp0"',
        'if not exist "bin\cst_launcher.exe" (echo Missing bin\cst_launcher.exe & pause & exit /b 1)',
        '"%~dp0bin\cst_launcher.exe" '+role+suffix,
        'set "CST_EXIT=%ERRORLEVEL%"',
        'if not "%CST_EXIT%"=="0" (echo CST launcher or engine returned %CST_EXIT% & pause)',
        'exit /b %CST_EXIT%'])
for role in ("host","guest"):
    cap=role.upper()
    launch(f"CST_{cap}.cmd",role,passthrough=True)
    launch(f"CST_{cap}_VISUAL.cmd",role,"--visual",True)
    launch(f"CST_LOCAL_{cap}.cmd",role,"--local --visual")
    launch(f"CST_LOCAL_{cap}_SAFE.cmd",role,"--local")
cmd("CST_LOCAL_PREPARE.cmd",["@echo off","setlocal",'cd /d "%~dp0"',
    '"%~dp0bin\cst_launcher.exe" host --local --prepare',
    'if errorlevel 1 (pause & exit /b 1)',
    '"%~dp0bin\cst_launcher.exe" guest --local --prepare',
    'if errorlevel 1 (pause & exit /b 1)',
    'echo Local profiles prepared. Original fsgame.ltx and saves are unchanged.',
    'pause'])
(runtime/"CST_0.10.2_README.txt").unlink(missing_ok=True)
(runtime/"CST_0.10.3_README.txt").write_text(
"""CST 0.10.3 - Player Replication / local two-client experimental test

INSTALL: close server and game, extract bin and CST launchers into your existing
OpenXRay Clear Sky installation. Keep your original fsgame.ltx, game archives,
gamedata and backups. New launcher launches the actual executable directly and
sets its environment, without using shell start to launch the game.

LOCAL TEST:
1. Close all game windows and the Probe. Start CST_SERVER.cmd.
2. Run CST_LOCAL_PREPARE.cmd to create separate cst_profiles/host and guest.
   Optional: while both games are closed, COPY the same working marsh save
   (.sav and matching .dds if present) into each profile's savedgames folder.
   Or start a new game in each profile. Do not move or delete original saves.
3. Run CST_LOCAL_HOST.cmd, load the save/start a new game, reach marsh.
4. Run CST_LOCAL_GUEST.cmd, load the same starting save/start a new game, reach marsh.
5. Check the server shows JOIN Host, JOIN Guest and MAP marsh for both.
   HUD should show one other player on map, and models: 1 if a proxy was created.
   Model creation does not guarantee visibility; move a short distance apart.
6. If visual mode crashes, use CST_LOCAL_HOST_SAFE.cmd and CST_LOCAL_GUEST_SAFE.cmd.
   Logs are in cst_profiles/host/logs and cst_profiles/guest/logs.
   If a second game cannot open or runs slowly, use a second PC on a trusted LAN.

The local fsgame copies use distinct app_data_root aliases and independent
user.ltx, saves and logs. Original fsgame.ltx is read only. Standard HOST/GUEST
launchers still use the original game profile and accept an optional IPv4 address.
Do not start both standard launchers simultaneously on the same PC. The
existing server defaults to localhost. Do not expose this unauthenticated
experimental server to the internet.

Player models are render-only proxies: neutral stalker for Host, Clear Sky
stalker for Guest. Animation is off pending asset-specific validation. There
is no unified NPC simulation, collision, inventory or story synchronization.
Local Windows game execution and in-game visibility require manual testing.
""",encoding="utf-8")
for role in ("HOST","GUEST"):
    assert "--local --visual" in (runtime/f"CST_LOCAL_{role}.cmd").read_text()
    assert "--local" in (runtime/f"CST_LOCAL_{role}_SAFE.cmd").read_text()
    assert "cst_launcher.exe" in (runtime/f"CST_{role}.cmd").read_text()
print("CST 0.10.3 overlay applied: isolated profiles, explicit launch, proxy diagnostics")
