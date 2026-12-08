"""CST 0.27.0: bounded persistent checkpoint history and verified downloads."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
copyfile("ci/cst_save_history.hpp","src/cst_save_history.hpp")
edit("src/cst_checkpoint.hpp","inline bool header_ok(const std::string& bytes) {",'''// Corruption detection only; not authentication.
inline uint64_t checksum(const std::string& bytes){
    uint64_t h=14695981039346656037ULL;
    for(unsigned char c:bytes){h^=c;h*=1099511628211ULL;}
    return h;
}
inline bool header_ok(const std::string& bytes) {''')
edit(server,'#include "cst_persistent_world.hpp"','#include "cst_persistent_world.hpp"\n#include "cst_save_history.hpp"')
edit(server,"    cst_persist::Checkpoint checkpoint;","    cst_save_history::Checkpoint checkpoint;")
transfer=Path("src/cst_checkpoint_bridge.inc")
edit(transfer,"    bool upload=false,first=false;\n    std::filesystem::path path;","    bool upload=false,first=false,history_only=false;\n    uint64_t selected_revision=0;\n    std::filesystem::path path;")
edit(transfer,'++generation; pending=false; path.clear(); result="IDLE";','++generation; pending=false; upload=false;first=false;history_only=false;selected_revision=0;path.clear(); result="IDLE";')
edit(transfer,"    bool upload=false, first=false, active=false;","    bool upload=false, first=false, active=false,history_only=false,verified=false;\n    uint64_t selected_revision=0,expected_checksum=0;")
edit(transfer,"generation=checkpoint.generation; path=checkpoint.path; upload=checkpoint.upload;first=checkpoint.first;",
    "generation=checkpoint.generation; path=checkpoint.path; upload=checkpoint.upload;first=checkpoint.first;\n                history_only=checkpoint.history_only;selected_revision=checkpoint.selected_revision;verified=false;expected_checksum=0;")
edit(transfer,"        if (start && upload) {","        if(start&&history_only){\n            if(!exchange(fd,\"CHECKPOINT HISTORY\",reply))return false;\n            if(reply.rfind(\"HISTORY \",0)==0&&reply.size()<160)finish(reply);\n            else finish(\"ERR history_unavailable\");\n            return true;\n        }\n        if (start && upload) {")
edit(transfer,'            command="META";','            command="META2 "+std::to_string(selected_revision);')
edit(transfer,'''        } else if (start) {
            std::istringstream meta(reply); std::string tag,extra;
            if (!(meta>>tag>>revision>>size) || tag!="SAVE" || meta>>extra || size<=12 || size>cst_checkpoint::limit) {
                finish("ERR no_checkpoint");return true;
            }
            bytes.reserve(size);''','''        } else if (start) {
            // Old servers understand only META. Never silently substitute
            // latest for a specifically requested historical revision.
            const bool legacy=!selected_revision&&reply=="ERR checkpoint";
            if(legacy){
                if(!exchange(fd,"CHECKPOINT META",reply))return false;
            }
            std::istringstream meta(reply); std::string tag,extra;
            if(!(meta>>tag>>revision>>size)||!revision||size<=12||size>cst_checkpoint::limit||
               (selected_revision&&revision!=selected_revision)){
                finish("ERR no_checkpoint");return true;
            }
            if(tag=="SAVE2"){
                if(!(meta>>expected_checksum)||meta>>extra){finish("ERR checkpoint_metadata");return true;}
                verified=true;
            }else if(tag!="SAVE"||!legacy||selected_revision||meta>>extra){
                finish("ERR checkpoint_metadata");return true;
            }
            bytes.reserve(size);''')
edit(transfer,'                if (!cst_checkpoint::header_ok(bytes)) {finish("ERR invalid_save");return true;}',
    '''                if (!cst_checkpoint::header_ok(bytes)) {finish("ERR invalid_save");return true;}
                if(verified&&cst_checkpoint::checksum(bytes)!=expected_checksum){finish("ERR checksum_mismatch");return true;}''')
edit(transfer,'const auto name="cst_team_"+stamp;','const auto name="cst_team_r"+std::to_string(revision)+"_"+stamp;')
# Preserve the legacy generated test and filename prefix; revision is metadata.
edit("src/bridge.h",'CST_API void cst_stop();','''CST_API int cst_checkpoint_history();
CST_API int cst_checkpoint_fetch_revision(unsigned long long revision,const char* path);
CST_API void cst_stop();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write("\n"+Path("ci/cst_save_history_api.inc").read_text(encoding="utf-8"))
edit(hook,"    CheckpointRequest checkpoint_request=nullptr;",'''    CheckpointRequest checkpoint_request=nullptr;
    using CheckpointHistory=int(*)();
    using CheckpointRevision=int(*)(unsigned long long,const char*);
    CheckpointHistory checkpoint_history=nullptr;
    CheckpointRevision checkpoint_revision=nullptr;''')
edit(hook,'        const bool publish=cmd.rfind("publish ",0)==0;', '''        if(cmd=="history"){
            if(checkpoint_history&&checkpoint_history()){
                watching_checkpoint=true;Msg("[CST campaign] History requested; check status.");
            }else Msg("[CST campaign] History unavailable or transfer pending.");
            return;
        }
        if(cmd.rfind("fetch ",0)==0){
            std::istringstream input(cmd.substr(6));unsigned long long rev=0;std::string extra;
            if(!(input>>rev)||!rev||input>>extra||cmd.substr(6).find_first_not_of("0123456789")!=std::string::npos){
                Msg("[CST campaign] Specify a positive revision from history.");return;
            }
            string_path path;FS.update_path(path,"$game_saves$","");
            if(checkpoint_revision&&checkpoint_revision(rev,path)){
                watching_checkpoint=true;Msg("[CST campaign] Historical checkpoint queued.");
            }else Msg("[CST campaign] Historical fetch unavailable or transfer pending.");
            return;
        }
        const bool publish=cmd.rfind("publish ",0)==0;''')
edit(hook,'publish <save name> | fetch | status (persistent network sessions retain the last committed save)',
    'publish <save name> | fetch [revision] | history | status')
edit(hook,"watching_checkpoint=false; checkpoint_request=nullptr; checkpoint_status=nullptr;",
    "watching_checkpoint=false;checkpoint_history=nullptr;checkpoint_revision=nullptr; checkpoint_request=nullptr; checkpoint_status=nullptr;")
edit(hook,'        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));',
    '''        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));
        checkpoint_history=reinterpret_cast<CheckpointHistory>(GetProcAddress(module,"cst_checkpoint_history"));
        checkpoint_revision=reinterpret_cast<CheckpointRevision>(GetProcAddress(module,"cst_checkpoint_fetch_revision"));''')
edit(hook,'            row("Use original Load Game after receipt.");',
    '''            row("Use original Load Game after receipt.");
            row("Console: cst_campaign history");
            row("cst_campaign fetch <revision>");''')
edit(hook,'row("CLEAR SKY TOGETHER 0.26.0",','row("CLEAR SKY TOGETHER 0.27.0",')
edit(hook,"[CST 0.26.0] frame hook active:","[CST 0.27.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.26.0","0.27.0")
copyfile("ci/save_history_test.cpp","tests/save_history_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_save_history_test tests/save_history_test.cpp)\nadd_test(NAME save_history COMMAND cst_save_history_test)\n")
old=Path("ci-runtime/CST_0.26.0_README.txt")
new=old.with_name("CST_0.27.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.26.0 - Cooperative Gameplay","0.27.0 - Advanced Save System",1)+"""

Advanced Save System: named persistent servers keep the latest complete
host checkpoint plus up to three prior revisions in fixed history slots.
Old session directories migrate without rewriting the existing save.
cst_campaign history lists revision:size pairs; cst_campaign fetch <revision>
downloads the selected revision as a new cst_team_r<revision>_<stamp>.sav.
cst_campaign fetch still requests latest. Modern downloads verify the
server-provided FNV-1a checksum before publishing the local save. This
detects accidental corruption, not malicious tampering or invalid game
scripts. Legacy latest downloads use the historical header-only check.
If archive writing fails, the new commit is rejected. If latest writing
fails after archiving, the latest remains valid and the oldest history
slot may have been replaced by a duplicate latest. Corrupt records block
startup; preserve backups. Local ephemeral servers keep latest only.
No automatic rollback, save loading, merged individual saves or stash
unfreezing. Loading a host save copies its character and world. Back up
all isolated game profiles and the closed persistent server directory.
Windows build and actual game-save compatibility validation pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.26.0","0.27.0")+
    "\n0.27.0: история до трёх предыдущих контрольных точек, cst_campaign history / fetch <revision>, "
    "контрольная сумма перед записью нового файла. Индивидуальные сохранения не объединяются, "
    "тайник не размораживается. Сборка вручную.\n",encoding="utf-8")
print("CST 0.27.0 Advanced Save System overlay applied")
