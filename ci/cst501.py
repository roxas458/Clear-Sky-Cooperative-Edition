"""CST 0.50.1: native cooperative UX."""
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
copyfile("ci/cst_native_model.hpp",root/"ui/cst_native_model.hpp")
copyfile("ci/cst_native_model.hpp","src/cst_native_model.hpp")
copyfile("ci/cst_native_storage.inc",root/"ui/cst_native_storage.inc")
copyfile("ci/cst_native_model_test.cpp","tests/cst_native_model_test.cpp")
edit(header,"#include <string>","#include <string>\n#ifdef _WIN32\n#include \"cst_native_model.hpp\"\n#endif")
edit(header,'    std::string m_cst_campaign="story_01",m_cst_name="Host",m_cst_ip="127.0.0.1",m_cst_status,m_cst_backup;',
    '''    std::string m_cst_campaign="story_01",m_cst_name="Host",m_cst_guest_name="Guest",m_cst_ip="127.0.0.1",m_cst_status,m_cst_backup;
    cst_native::Page m_cst_page=cst_native::Page::Home,m_cst_browser_return=cst_native::Page::Home;
    cst_native::Action m_cst_field=cst_native::Action::Name;
    cst_native::Editor m_cst_editor;
    std::vector<cst_native::Row> m_cst_rows;
    std::vector<std::string> m_cst_entries,m_cst_saved;
    std::size_t m_cst_offset=0;
    bool m_cst_abandoned=false;
    void CstPage(cst_native::Page page);
    void CstBack();
    std::string& CstField();''')
edit(menu,'    m_cst_edit=-1;m_cst_start=false;', '    m_cst_edit=-1;m_cst_start=false;m_cst_abandoned=true;')
edit(menu,'    else if(m_page==epi_cst)return static_cast<int>(m_cst_buttons.size());',
    '    else if(m_page==epi_cst)return static_cast<int>(m_cst_rows.size());')
edit(menu,'#include "cst_native_page.inc"',
    '#ifdef _WIN32\n#include <fstream>\n#include "cst_native_storage.inc"\n#endif\n#include "cst_native_page.inc"')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_model_test tests/cst_native_model_test.cpp)\nadd_test(NAME native_menu_ux COMMAND cst_native_model_test)\n")
edit("src/cst_server_browser.hpp",'version="0.50.0"','version="0.50.1"')
edit("src/cst_coop_menu.cpp","0.50.0","0.50.1",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.50.0",','row("CLEAR SKY TOGETHER 0.50.1",')
edit(hook,"[CST 0.50.0] frame hook active:","[CST 0.50.1] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.50.0","0.50.1")
old=Path("ci-runtime/CST_0.50.0_README.txt")
new=old.with_name("CST_0.50.1_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.50.0 - Cooperative Beta","0.50.1 - Native Menu UX",1)+"""

Native Menu UX: separate Create, Continue and Join pages, local campaign
picker, saved IP list, paging and keyboard editing with explicit paste.
All configuration stays in the game. Existing launch helper still
restarts into the isolated profile. No gameplay validation implied.
See NATIVE_MENU_UX_051.md. Automatic builds on the development branch.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.50.0","0.50.1")+
    "\n0.50.1: внутриигровые страницы создания, продолжения и подключения; списки кампаний и серверов; удобный ввод.\n",encoding="utf-8")
copyfile("ci/NATIVE_MENU_UX_051.md","ci-runtime/NATIVE_MENU_UX_051.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.50.1 Native Menu UX overlay applied")
