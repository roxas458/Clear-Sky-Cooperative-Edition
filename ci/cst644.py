"""CST 0.64.4: shared combat."""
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
# Derive bounded observational events only from the accepted WPACK path.
copyfile("ci/cst_combat_journal.hpp","src/cst_combat_journal.hpp")
copyfile("ci/combat_journal_test.cpp","tests/combat_journal_test.cpp")
edit(server,'static cst_pre::Room cst_pre_room;',
    '#include "cst_combat_journal.hpp"\nstatic cst_pre::Room cst_pre_room;\nstatic cst_combat::Journal cst_combat_journal;')
# Each existing world invalidation also invalidates the journal. Keep the
# original expression shape for conditional and comma-expression callers.
p=Path(server);s=p.read_text(encoding="utf-8")
anchor="world.alife.host_changed()"
if not s.count(anchor):raise RuntimeError("Missing world invalidation")
p.write_text(s.replace(anchor,"(world.alife.host_changed(),cst_combat_journal.clear())"),encoding="utf-8")
edit(server,'world.alife=std::move(candidate); return "OK WPACK";',
    '''cst_combat_journal.observe(id,world.players.at(id).level,candidate.live.entities);
        world.alife=std::move(candidate); return "OK WPACK";''')
edit(server,'    if(op=="ACTORLIFE")',
    '''    if(op=="COMBATINFO"||op=="COMBATPAGE"){
        const auto host=world.players.find(world.host);
        if(host==world.players.end()||world.alife.expired())cst_combat_journal.clear();
        else cst_combat_journal.expire(world.host,host->second.level);
        if(host==world.players.end()||host->second.level.empty()||
           world.players.at(id).level!=host->second.level)return "ERR combat_unavailable";
        if(op=="COMBATINFO")return end(in)?cst_combat_journal.info():"ERR combat_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,after=0,count=0;
        if(!(in>>a>>b>>c>>d)||!end(in)||!cst_authority::number(a,epoch)||
           !cst_authority::number(b,revision)||!cst_authority::number(c,after)||
           !cst_authority::number(d,count)||!count||count>cst_combat::max_page)return "ERR combat_page";
        return cst_combat_journal.page(epoch,revision,after,static_cast<unsigned>(count));
    }
    if(op=="ACTORLIFE")''')
# Existing native health path now requires a stable host health observation
# as well as a confirmed identity. The journal is diagnostic, not replayed.
edit(hook,'if(cst_exp::health_target(here,host,target_health)&&npc->cst_apply_health(target_health))++npc_health_applied;',
    'if(confirmed.health_confirmed.count(match.host_id)&&cst_exp::health_target(here,host,target_health)&&npc->cst_apply_health(target_health))++npc_health_applied;')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_combat_journal_test tests/combat_journal_test.cpp)\nadd_test(NAME shared_combat_journal COMMAND cst_combat_journal_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.3"','version="0.64.4"')
edit("src/cst_coop_menu.cpp","0.64.3","0.64.4",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.3",','row("CLEAR SKY TOGETHER 0.64.4",')
edit(hook,"[CST 0.64.3] frame hook active:","[CST 0.64.4] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.3","0.64.4")
old=Path("ci-runtime/CST_0.64.3_README.txt")
new=old.with_name("CST_0.64.4_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.3 - AI Authority","0.64.4 - Shared Combat",1)+"""

Shared Combat: bounded host-observed NPC health/life journal,
same-map revision-checked reads and stable health confirmation.
No guest hit submission or authoritative combat simulation.
See SHARED_COMBAT_0644.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.3","0.64.4")+
    "\n0.64.4: серверный журнал изменений состояния NPC и подтверждение здоровья по двум снимкам.\n",encoding="utf-8")
copyfile("ci/SHARED_COMBAT_0644.md","ci-runtime/SHARED_COMBAT_0644.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.4 Shared Combat overlay applied")
