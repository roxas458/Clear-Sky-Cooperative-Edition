"""CST 0.16.1 - invalidate A-Life state across same-level save loads."""

from pathlib import Path


def edit(path, replacements):
    path = Path(path)
    source = path.read_text(encoding="utf-8")
    for old, new in replacements:
        if source.count(old) != 1:
            raise RuntimeError(f"{path}: expected one anchor: {old[:100]}")
        source = source.replace(old, new, 1)
    path.write_text(source, encoding="utf-8")


engine = Path("upstream/src/xrGame")

edit("src/bridge.cpp", [
    ('#include <algorithm>', '#include <algorithm>\n#include <utility>\n#include "cst_reload_guard.hpp"'),
    ('std::string pending, status="OFFLINE";',
     'std::string pending, status="OFFLINE";\nbool hide_pending=false;'),
    ('bool world_enabled=false, world_busy=false;',
     'bool world_enabled=false, world_busy=false;\nuint64_t world_generation=0;'),
    ('''void reset_world(const char* reason) {world_snapshot.clear();world_pending.clear();world_busy=false;current_self=current_host=0;world_result=reason;reset_coop();}''',
     '''void reset_world_cache(const char* reason) {
    world_snapshot.clear();
    world_pending.clear();
    world_busy=false;
    world_result=reason;
    ++world_generation;
}
void reset_world(const char* reason) {reset_world_cache(reason);current_self=current_host=0;reset_coop();}'''),
    ('''            { std::lock_guard<std::mutex> l(data); p=pending; }
            if(!p.empty() && (!exchange(s.fd,p,reply) || reply!="OK POS" && reply!="OK POSE" && reply!="OK HIDE")) { report("ERROR position"); return; }''',
     '''            bool hide=false;
            uint64_t pose_generation=0;
            {
                std::lock_guard<std::mutex> l(data);
                hide=std::exchange(hide_pending,false);
                p=pending;
                pose_generation=world_generation;
            }
            // A new position from the same map must not overwrite an unload.
            if(hide&&(!exchange(s.fd,"HIDE",reply)||reply!="OK HIDE")) { report("ERROR hide"); return; }
            if(!p.empty()&&(!exchange(s.fd,p,reply)||(reply!="OK POS"&&reply!="OK POSE"))) { report("ERROR position"); return; }'''),
    ('''players.update(poses,self,now_seconds()); status=reply;''',
     '''if(cst_reload::accept_pose(pose_generation,world_generation,hide_pending,!p.empty()))players.update(poses,self,now_seconds()); status=reply;'''),
    ('''world_snapshot.clear(); world_pending.clear(); world_result=host?"HOST_CHANGED":"WAIT_HOST";''',
     '''reset_world_cache(host?"HOST_CHANGED":"WAIT_HOST");'''),
    ('''                std::string batch;bool enabled=false;
                {std::lock_guard<std::mutex> l(data);enabled=world_enabled;if(enabled) {batch.swap(world_pending);world_busy=!batch.empty();}}''',
     '''                std::string batch;
                bool enabled=false;
                uint64_t generation=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    enabled=world_enabled&&!hide_pending;
                    generation=world_generation;
                    if(enabled){batch.swap(world_pending);world_busy=!batch.empty();}
                }'''),
    ('''{std::lock_guard<std::mutex> l(data);world_busy=false;if(world_enabled) world_result=accepted?"COMMITTED":"ERR rejected";}''',
     '''{std::lock_guard<std::mutex> l(data);if(generation==world_generation){world_busy=false;world_result=accepted?"COMMITTED":"ERR rejected";}}'''),
    ('''if(world_enabled) {if(reply.rfind("WORLD ",0)==0)''',
     '''if(world_enabled&&generation==world_generation) {if(reply.rfind("WORLD ",0)==0)'''),
    ('''{std::lock_guard<std::mutex> l(data);enabled=zone_enabled;gen=zone_generation;scan.swap(zone_pending);}''',
     '''{
                    std::lock_guard<std::mutex> l(data);
                    enabled=zone_enabled&&!hide_pending;
                    gen=zone_generation;
                    if(enabled)scan.swap(zone_pending);
                }'''),
    ('''pending.clear(); players.clear(); status="OFFLINE";''',
     '''pending.clear(); hide_pending=false; players.clear(); status="OFFLINE";'''),
    ('''    try { std::lock_guard<std::mutex> l(data); if(stop) return 0; pending="HIDE"; players.clear(); reset_coop(); return 1; } catch(...) {return 0;}''',
     '''    try {
        std::lock_guard<std::mutex> l(data);
        if(stop)return 0;
        pending.clear();
        hide_pending=true;
        players.clear();
        reset_world_cache(world_enabled?"READY":"OFF");
        reset_coop();
        return 1;
    }catch(...){return 0;}'''),
    ('''if(!world_enabled){world_snapshot.clear();world_pending.clear();world_result="OFF";}''',
     '''if(!world_enabled){reset_world_cache("OFF");}'''),
])

edit(engine / "GamePersistent.cpp", [
    ('void CGamePersistent::OnEvent(EVENT E, u64 P1, u64 P2)',
     'void cst_before_quick_load();\n\nvoid CGamePersistent::OnEvent(EVENT E, u64 P1, u64 P2)'),
    ('        Level().remove_objects();',
     '        cst_before_quick_load();\n        Level().remove_objects();'),
])

edit(engine / "cst_engine_hook.hpp", [
    ('    void shutdown() {', '''    void before_quick_load() {
        if(!clear)return;
        reset_zone_view();
        clear();
        clear_players();
        clear_npc();
        replica.clear();
        hud_text.clear();
        reset_session();
        reset_interactions();
        reset_story_view();
        next=next_world=next_inv_scan={};
        Msg("[CST] cleared co-op state before quick load");
    }
    void shutdown() {'''),
    ('inline void shutdown() { hook.shutdown(); }',
     'inline void shutdown() { hook.shutdown(); }\ninline void before_quick_load() { hook.before_quick_load(); }'),
    ('inline void shutdown() {}', 'inline void shutdown() {} inline void before_quick_load() {}'),
    ('start CST_HOST.cmd or CST_GUEST.cmd', 'start multiplayer from CST_LAUNCHER.exe'),
    ('[CST 0.16.0] frame hook active:', '[CST 0.16.1] frame hook active:'),
])

with (engine / "Level.cpp").open("a", encoding="utf-8") as file:
    file.write("\nvoid cst_before_quick_load() { cst_engine::before_quick_load(); }\n")

edit("CMakeLists.txt", [("VERSION 0.16.0", "VERSION 0.16.1")])
edit("src/cst_launcher.cpp", [("[CST 0.16.0]", "[CST 0.16.1]")])
edit("src/cst_gui.cpp", [("CLEAR SKY TOGETHER  /  0.16.0", "CLEAR SKY TOGETHER  /  0.16.1")])
edit("src/server.cpp", [("Clear Sky Together 0.16.0 |", "Clear Sky Together 0.16.1 |")])
for name in ("session", "living_wire", "inventory", "interactions", "story", "zone_wire"):
    edit(f"tests/{name}_test.py", [("Clear Sky Together 0.16.0", "Clear Sky Together 0.16.1")])

readme = Path("ci-runtime/CST_0.16.0_README.txt")
notes = readme.read_text(encoding="utf-8").replace(
    "0.16.0 - Full A-Life foundation", "0.16.1 - Stability & Validation", 1
)
notes += """
0.16.1 resets the local A-Life census before a same-level quick load and
sends the server an unload before advertising the new player position.
Offline corrections require adjacent host revisions from the same map.

In Local two-player test, start with offline graph movement disabled.
Load both profiles on the same map and run cst_zone list. Quick-load a
save on that map as Host. Check the Host log for "cleared co-op state
before quick load", the server log for the renewed [MAP] entry, and the
Guest HUD / cst_zone list for a fresh census. Then repeat after a map
transition and after returning to the main menu. Test offline movement
separately using backed-up profiles. For rollback, close the game and
restore the 0.16.0 archive and backed-up profiles.
"""
Path("ci-runtime/CST_0.16.1_README.txt").write_text(notes, encoding="utf-8")
readme.unlink()
Path("ci-runtime/CST_README.txt").write_text(
    """Clear Sky Together 0.16.1 — экспериментальная сборка для Чистого Неба 1.5.10.

Сделайте резервную копию игры и сохранений. Распакуйте сборку в тестовую
копию игры с ресурсами OpenXRay для Clear Sky. Откройте CST_LAUNCHER.exe,
выберите Local two-player test и нажмите PLAY. Для обычной игры в лаунчере
есть режим Single player. Для первого теста оставьте Offline A-Life graph
movement выключенным.

Для проверки 0.16.1 загрузите обоих игроков на одну карту. Выполните
cst_zone list в игровой консоли гостя. Затем быстро загрузите сохранение
на этой же карте у хоста. В журнале хоста найдите строку «cleared co-op
state before quick load», а в окне сервера — новую запись [MAP] для хоста.
Проверьте, что у гостя снова появляется свежая сводка cst_zone list.

Настройки лаунчера, детали и откат описаны в CST_0.16.1_README.txt.
""",
    encoding="utf-8",
)
print("CST 0.16.1 quick-load and A-Life stability overlay applied")
