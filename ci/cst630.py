"""CST 0.63.0: native NPC integration."""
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
# New policy is copied after 0.16.8 installed the indexed identity helpers.
for folder in (Path("engine"),root):
    copyfile("ci/cst_npc_binding.hpp",folder/"cst_npc_binding.hpp")
copyfile("ci/npc_binding_test.cpp","tests/npc_binding_test.cpp")
edit(hook,'#include "cst_native_npc.hpp"','#include "cst_native_npc.hpp"\n#include "cst_npc_binding.hpp"')
edit(hook,'    cst_native::Gate native_gate;',
    '    cst_native::Gate native_gate;\n    cst_npc_binding::Confirmations npc_bindings;\n    unsigned npc_pending=0,npc_unmatched=0,npc_excluded=0;')
edit(hook,'        if(!native_npc||!world_role||world_role()!=1||!replica.owner||replica.level!=map)return;',
    '''        if(!native_npc||!world_role||world_role()!=1||!replica.owner||replica.level!=map){
            npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=0;return;
        }''')
edit(hook,'        const auto matches=cst_native::match(replica.records,npc_local);',
    '''        const auto confirmed=npc_bindings.update(replica.owner,replica.revision,map,replica.records,npc_local);
        const auto& matches=confirmed.confirmed;
        npc_pending=confirmed.pending;npc_unmatched=confirmed.unmatched;npc_excluded=confirmed.excluded;''')
edit(hook,'            const auto here=describe(*npc,map);\n            cst_native::Step step;',
    '''            const auto here=describe(*npc,map);
            // Revalidate the actual engine object after the identity lookup.
            // No movement for story/script/dialog/animation-controlled NPCs.
            if(!cst_npc_binding::eligible(here,host)||!npc->cst_can_follow()){++native_skipped;continue;}
            cst_native::Step step;''')
edit(hook,'native_gate.clear();native_applied=native_matched=native_skipped=0;',
    'native_gate.clear();npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=0;native_applied=native_matched=native_skipped=0;')
edit(hook,'else {native_applied=native_matched=native_skipped=0;}',
    'else {npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=0;native_applied=native_matched=native_skipped=0;}')
edit(hook,'if(native_npc)npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);',
    '''if(native_npc){
                npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);
                npc_hud+=" pending "+std::to_string(npc_pending)+" unmatched "+std::to_string(npc_unmatched)+" excluded "+std::to_string(npc_excluded);
            }''')
edit(header,'    bool m_cst_room_pending=false;',
    '    bool m_cst_native_npc=false;\n    bool m_cst_room_pending=false;')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_binding_test tests/npc_binding_test.cpp)\nadd_test(NAME npc_binding_confirmation COMMAND cst_npc_binding_test)\n")
edit("src/cst_server_browser.hpp",'version="0.62.0"','version="0.63.0"')
edit("src/cst_coop_menu.cpp","0.62.0","0.63.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.62.0",','row("CLEAR SKY TOGETHER 0.63.0",')
edit(hook,"[CST 0.62.0] frame hook active:","[CST 0.63.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.62.0","0.63.0")
old=Path("ci-runtime/CST_0.62.0_README.txt")
new=old.with_name("CST_0.63.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.62.0 - Native Actor Lifecycle","0.63.0 - Native NPC Integration",1)+"""

Native NPC Integration: opt-in guest main-menu NPC position reconciliation,
two distinct host snapshots for unique binding, fresh native object checks,
and coverage diagnostics. No shared NPC spawn, death or AI ownership.
See NATIVE_NPC_INTEGRATION_063.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.62.0","0.63.0")+
    "\n0.63.0: включаемая в меню синхронизация уже загруженных NPC, подтверждение идентичности и диагностика совпадений.\n",encoding="utf-8")
copyfile("ci/NATIVE_NPC_INTEGRATION_063.md","ci-runtime/NATIVE_NPC_INTEGRATION_063.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.63.0 Native NPC Integration overlay applied")
