"""CST 0.33.0: independent native dedicated-world runtime experiment."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
# Use the actual native scheduler rather than synthetic server ticks.
# Synchronous execution in this dedicated diagnostic mode avoids racing
# the log evidence with parallel jobs. Normal gameplay is unchanged.
edit(root/"alife_update_manager.h","    bool m_first_time;",
    "    bool m_first_time;\n    u64 m_cst_probe_ticks=0;\n    u32 m_cst_probe_last=0;")
edit(root/"alife_update_manager.cpp",
    "    if (!m_first_time && g_mt_config.test(mtALife))",
    "    const bool cst_probe=GEnv.isDedicatedServer && strstr(Core.Params,\"-cst_world_probe\");\n    if (!cst_probe && !m_first_time && g_mt_config.test(mtALife))")
edit(root/"alife_update_manager.cpp",
    "    update();\n    STOP_PROFILE\n}",
    """    update();
    STOP_PROFILE
    if(cst_probe && !m_changing_level){
        ++m_cst_probe_ticks;
        const u32 now=Device.dwTimeGlobal;
        if(m_cst_probe_ticks==1 || now-m_cst_probe_last>=5000){
            m_cst_probe_last=now;
            Msg("[CST Dedicated World] tick=%llu game_ms=%llu objects=%u registry_actor=%d local_entity=%d",
                (unsigned long long)m_cst_probe_ticks,
                (unsigned long long)time_manager().game_time(),
                (unsigned)objects().objects().size(),
                graph().actor()?1:0,
                (g_pGameLevel && Level().CurrentEntity())?1:0);
        }
    }
}""")
# Do not make a successful probe claim from the relay. The new response
# explicitly identifies the current backend and the unmet integration gate.
edit(server,'    if(op=="CAMPAIGNINFO" && end(in)){',
    '''    if(op=="WORLDBACKEND" && end(in))
        return "WORLDBACKEND 1 host_relay native_probe_available remote_actor_backend_unavailable";
    if(op=="CAMPAIGNINFO" && end(in)){''')

edit(hook,'row("CLEAR SKY TOGETHER 0.32.0",','row("CLEAR SKY TOGETHER 0.33.0",')
edit(hook,"[CST 0.32.0] frame hook active:","[CST 0.33.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.32.0","0.33.0")
old=Path("ci-runtime/CST_0.32.0_README.txt")
new=old.with_name("CST_0.33.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.32.0 - Architecture Overhaul","0.33.0 - Dedicated World",1)+"""

Dedicated World: experimental native OpenXRay dedicated process, isolated
filesystem profile, optional copied save, actual A-Life scheduler tick
diagnostics and explicit backend status. Use cst_world_probe.py after a
manual Windows build. The native single-player path still creates a direct
local client and a registry actor; no claim of actorless world simulation.
The probe does not join the CST relay or enable guests. It does not modify
existing saves. Native multiplayer actors and authoritative replication
remain future work. See DEDICATED_WORLD_033.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.32.0","0.33.0")+
    "\n0.33.0: выделенный экспериментальный процесс OpenXRay, диагностика реальных тиков A-Life. "
    "Проверка изолирована от обычных профилей; подключение игроков к нему ещё не реализовано.\n",encoding="utf-8")
copyfile("ci/cst_world_probe.py","ci-runtime/cst_world_probe.py")
copyfile("ci/DEDICATED_WORLD_033.md","ci-runtime/DEDICATED_WORLD_033.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.33.0 Dedicated World overlay applied")
