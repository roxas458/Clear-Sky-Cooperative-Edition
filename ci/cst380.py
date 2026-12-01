"""CST 0.38.0: native main menu entry and cooperative session setup."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
menu=root/"ui/UIMMShniaga.cpp"
copyfile("ci/cst_coop_menu_native.inc",root/"ui/cst_coop_menu_native.inc")
copyfile("ci/cst_coop_menu_model.hpp","src/cst_coop_menu_model.hpp")
copyfile("ci/cst_coop_menu.cpp","src/cst_coop_menu.cpp")
copyfile("ci/coop_menu_test.cpp","tests/coop_menu_test.cpp")
edit(menu,'#include "UIHelper.h"','#include "UIHelper.h"\n#include "cst_coop_menu_native.inc"')
# Reuse native menu font, colour, geometry, focus and wheel animation.
# Only append to the initial main menu (not the pause menu or network page).
edit(menu,'    xml_doc.SetLocalRoot(xml_doc.GetRoot());\n}',
    '''    xml_doc.SetLocalRoot(xml_doc.GetRoot());
#ifdef _WIN32
    if(&lst==&m_buttons&&!g_pGameLevel&&!GEnv.isDedicatedServer&&
        (!xr_strcmp(path,"menu_main")||!xr_strcmp(path,"menu_main_last_save")||!xr_strcmp(path,"menu_main_logout"))){
        auto* st=xr_new<CUIStatic>("Button");
        st->SetWndPos(Fvector2().set(0,0));
        st->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),button_height));
        st->SetFont(pF);st->SetTextComplexMode(false);
        st->SetText("Cooperative");st->SetTextColor(color);
        st->SetTextAlignment(CGameFont::alCenter);st->SetVTextAlignment(valCenter);
        st->SetWindowName("btn_cst_coop");st->SetMessageTarget(this);
        auto where=lst.begin();
        while(where!=lst.end()&&xr_strcmp((*where)->WindowName(),"btn_net_game")&&
            xr_strcmp((*where)->WindowName(),"btn_multiplayer")&&xr_strcmp((*where)->WindowName(),"btn_options"))++where;
        lst.insert(where,st);
    }
#endif
}''')
edit(menu,'    if (0 == xr_strcmp("btn_new_game", m_selected->WindowName()))',
    '''#ifdef _WIN32
    if(m_selected&&!xr_strcmp("btn_cst_coop",m_selected->WindowName())){
        cst_open_cooperative_menu();return;
    }
#endif
    if (0 == xr_strcmp("btn_new_game", m_selected->WindowName()))''')
# Existing SelectBtn iterates main-page length even on shorter subpages.
# Adding one main row makes this mismatch more dangerous; select only
# within the active vector. No XML or script replacement.
p=menu;s=p.read_text(encoding="utf-8")
a=s.index("void CUIMMShniaga::SelectBtn(CUIWindow* btn)")
b=s.index("\nvoid CUIMMShniaga::Draw()",a)
s=s[:a]+'''void CUIMMShniaga::SelectBtn(CUIWindow* btn)
{
    const xr_vector<CUIStatic*>* list=nullptr;
    if(m_page==epi_main)list=&m_buttons;
    else if(m_page==epi_new_game)list=&m_buttons_new;
    else if(m_page==epi_new_network_game)list=&m_buttons_new_network;
    if(!list)return;
    for(size_t i=0;i<list->size();++i)
        if((*list)[i]==btn){SelectBtn(static_cast<int>(i));return;}
}
'''+s[b:]
p.write_text(s,encoding="utf-8")

edit(hook,'row("CLEAR SKY TOGETHER 0.37.0",','row("CLEAR SKY TOGETHER 0.38.0",')
edit(hook,"[CST 0.37.0] frame hook active:","[CST 0.38.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.37.0","0.38.0")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("""
add_executable(cst_coop_menu_test tests/coop_menu_test.cpp)
add_test(NAME coop_menu_plan COMMAND cst_coop_menu_test)
if(WIN32)
  add_executable(cst_coop_menu WIN32 src/cst_coop_menu.cpp)
  target_link_libraries(cst_coop_menu PRIVATE user32 gdi32 shell32)
  add_test(NAME coop_menu_gui_selftest COMMAND cst_coop_menu --self-test)
endif()
""")
old=Path("ci-runtime/CST_0.37.0_README.txt")
new=old.with_name("CST_0.38.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.37.0 - Shared Saves","0.38.0 - Cooperative Menu",1)+"""

Cooperative Menu: native Cooperative entry in the initial main menu,
using the original font and menu navigation without replacing game XML.
The entry opens bin/cst_coop_menu.exe (Russian Windows setup window)
and exits the original engine after confirmation. Create or resume a
named campaign, join by IPv4, or restart in single player. The setup
waits for the parent process to close and uses the existing isolated
LAN launcher worker. Original manual save loading remains necessary.
A native in-game configuration dialog, server browser and automatic
shared save loading are not implemented. See COOPERATIVE_MENU_038.md.
Manual builds only.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.37.0","0.38.0")+
    "\n0.38.0: пункт Cooperative в главном меню; окно настройки кампании, продолжение и IP-подключение. "
    "Профили изолированы, смена режима с перезапуском. Сборка вручную.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_MENU_038.md","ci-runtime/COOPERATIVE_MENU_038.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.38.0 Cooperative Menu overlay applied")
