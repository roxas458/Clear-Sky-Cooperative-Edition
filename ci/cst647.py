"""CST 0.64.7: shared objects."""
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
# Reservations are diagnostic/preparatory; no native inventory authority.
copyfile("ci/cst_object_reservation.hpp","src/cst_object_reservation.hpp")
copyfile("ci/object_reservation_test.cpp","tests/object_reservation_test.cpp")
edit(server,'    if(op=="DYNREAD" && end(in))',
    '''    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){
        auto& ledger=world.dynamic_world.reservations;
        const auto now=cst_dynamic::Clock::now();
        const auto& p=world.players.at(id);
        if(op=="OBJECTINFO")return end(in)?ledger.info(world.host,p.level,now):"ERR object_arguments";
        std::string a,b;uint64_t rev=0,object=0;
        if(!(in>>a)||!cst_authority::number(a,rev)||!rev)return "ERR object_arguments";
        if(op=="OBJECTCANCEL")return end(in)?ledger.cancel(id,rev,now):"ERR object_arguments";
        if(!(in>>b)||!end(in)||!cst_authority::number(b,object)||!object||object>65535)return "ERR object_arguments";
        const bool ready=p.alive&&!p.level.empty()&&now>=p.presence_at&&now-p.presence_at<std::chrono::seconds(3);
        return ledger.reserve(id,world.host,p.level,rev,static_cast<unsigned>(object),p.x,p.y,p.z,ready,now);
    }
    if(op=="DYNREAD" && end(in))''')
# Revoke the player's provisional lease when the native scope is lost.
edit(server,'if(op=="HIDE" && end(in)) { world.stash.scope_changed();',
    'if(op=="HIDE" && end(in)) { world.dynamic_world.reservations.leave(id); world.stash.scope_changed();')
edit(server,'if(p.level!=level) {if(!p.level.empty())world.stash.scope_changed();',
    'if(p.level!=level) {world.dynamic_world.reservations.leave(id);if(!p.level.empty())world.stash.scope_changed();')
edit(server,'if(id){world.stash.leave(id);world.travel.leave(id);world.inventory.leave(id);',
    'if(id){world.dynamic_world.reservations.leave(id);world.stash.leave(id);world.travel.leave(id);world.inventory.leave(id);')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_object_reservation_test tests/object_reservation_test.cpp)\nadd_test(NAME shared_objects COMMAND cst_object_reservation_test)\n")
edit("src/cst_server_browser.hpp",'version="0.64.6"','version="0.64.7"')
edit("src/cst_coop_menu.cpp","0.64.6","0.64.7",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.64.6",','row("CLEAR SKY TOGETHER 0.64.7",')
edit(hook,"[CST 0.64.6] frame hook active:","[CST 0.64.7] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.64.6","0.64.7")
old=Path("ci-runtime/CST_0.64.6_README.txt")
new=old.with_name("CST_0.64.7_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.64.6 - Shared Environment","0.64.7 - Shared Objects",1)+"""

Shared Objects: provisional exclusive ground/artefact reservations
from consecutive complete host samples, scope and identity validation,
and loaded object diagnostics. No native pickup or item grant.
See SHARED_OBJECTS_0647.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.64.6","0.64.7")+
    "\n0.64.7: предварительное резервирование предметов и артефактов, проверка идентичности и диагностика объектов.\n",encoding="utf-8")
copyfile("ci/SHARED_OBJECTS_0647.md","ci-runtime/SHARED_OBJECTS_0647.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.64.7 Shared Objects overlay applied")
