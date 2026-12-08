"""CST 0.65.1: Shared Game Start."""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
# The first-only path shares the existing checkpoint persistence, but cannot
# replace any already committed checkpoint, even if the host retries.
edit(server,'    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);',
    '''    if(op=="FIRSTCHECKPOINT"){
        if(!world.campaign.enabled()||world.disk.fault||!id||id!=world.host)
            return "ERR host_only";
        if(!world.checkpoint.published.empty())return "ERR first_checkpoint_exists";
        std::string action;
        if(!(in>>action)||(action!="START"&&action!="PUT"&&action!="COMMIT"))
            return "ERR checkpoint";
        std::string tail;std::getline(in,tail);
        std::istringstream first(action+tail);
        return world.checkpoint.process(id,world.host,first);
    }
    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);''')
copyfile("ci/cst_shared_start.hpp","src/cst_shared_start.hpp")
copyfile("ci/cst_shared_start.hpp",root/"cst_shared_start.hpp")
copyfile("ci/cst_first_save_engine.inc",root/"cst_first_save_engine.inc")
copyfile("ci/cst_shared_start_test.cpp","tests/cst_shared_start_test.cpp")
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('\n#include "cst_first_save_engine.inc"\n')
console=root/"console_commands.cpp"
edit(console,'class CCC_ALifeSave : public IConsole_Command',
    'void cst_first_save_intent(const char* name);\nclass CCC_ALifeSave : public IConsole_Command')
edit(console,'            net_packet.w_u8(1);\n            Level().Send(net_packet, net_flags(TRUE));',
    '            net_packet.w_u8(1);\n            cst_first_save_intent(S);\n            Level().Send(net_packet, net_flags(TRUE));')
storage=root/"alife_storage_manager.cpp"
edit(storage,'void cst_remember_last_save();',
    'void cst_remember_last_save();\nvoid cst_first_save_written(const char* name,const char* path);')
edit(storage,'    FS.w_close(writer);\n#ifdef DEBUG',
    '    FS.w_close(writer);\n    if(update_name)cst_first_save_written(save_name,temp);\n#ifdef DEBUG')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_start_test tests/cst_shared_start_test.cpp)\nadd_test(NAME shared_game_start COMMAND cst_shared_start_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.0"','version="0.65.1"')
edit("src/cst_coop_menu.cpp","0.65.0","0.65.1",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.0",','row("CLEAR SKY TOGETHER 0.65.1",')
edit(hook,"[CST 0.65.0] frame hook active:","[CST 0.65.1] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.0","0.65.1")
old=Path("ci-runtime/CST_0.65.0_README.txt")
new=old.with_name("CST_0.65.1_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.0 - Cooperative Campaign","0.65.1 - Shared Game Start",1)+"""

Shared Game Start: approved guests wait in their original lobby for the
first checkpoint; a fresh host's completed explicitly named save is queued
for first-only publication. The guest receives and verifies that checkpoint
before entering the game. This does not synchronize the introduction itself.
See SHARED_GAME_START_0651.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.0","0.65.1",1)+
    "\n0.65.1: ожидание первой точки в лобби и автоматическая публикация первого именованного сохранения хоста.\n",encoding="utf-8")
copyfile("ci/SHARED_GAME_START_0651.md","ci-runtime/SHARED_GAME_START_0651.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.1 Shared Game Start overlay applied")
