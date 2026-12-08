"""CST 0.50.0: Cooperative Beta candidate and connection diagnostics."""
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
copyfile("ci/cst_beta_menu.inc","src/cst_beta_menu.inc")
edit(gui,'#include "cst_browser_menu.inc"','#include "cst_browser_menu.inc"\n#include "cst_beta_menu.inc"')
edit(gui,'BROWSER_REMOVE, BROWSER_REFRESH };','BROWSER_REMOVE, BROWSER_REFRESH, BETA_CHECK };')
edit(gui,'    if(m==Mode::Join&&!browser_join_ok(ip))return;',
    '    if(m==Mode::Join&&!beta_join_ok(ip))return;')
edit(gui,'    browser_tick();','    browser_tick();\n    beta_tick();')
edit(gui,'            browser_load();browser_refresh();',
    '''            control(L"BUTTON",L"Check connection",WS_TABSTOP,20,582,525,32,BETA_CHECK);
            browser_load();browser_refresh();''')
edit(gui,'            if(LOWORD(wp)==BROWSER_ADD)browser_add();',
    '''            if(LOWORD(wp)==BETA_CHECK)beta_probe(ascii(get(address)));
            else if(LOWORD(wp)==BROWSER_ADD)browser_add();''')
edit(gui,'590,635,nullptr','590,680,nullptr')
edit(gui,'CLEAR SKY TOGETHER  /  0.49.0','CLEAR SKY TOGETHER BETA  /  0.49.0')
# Keep the original short main-menu entry introduced by 0.38.0.
edit(root/"ui/UIMMShniaga.cpp",'st->SetText("Cooperative");','st->SetText("Cooperative");')
# Native configuration page, without the desktop setup on menu click.
menu=root/"ui/UIMMShniaga.cpp"
header=root/"ui/UIMMShniaga.h"
copyfile("ci/cst_native_page.inc",root/"ui/cst_native_page.inc")
copyfile("ci/cst_native_handoff.inc","src/cst_native_handoff.inc")
edit(header,"#pragma once","#pragma once\n#include <string>")
edit(header,"        epi_none","        epi_cst,\n        epi_none")
edit(header,"    xr_vector<CUIStatic*> m_buttons_new_network;",
    """    xr_vector<CUIStatic*> m_buttons_new_network;
#ifdef _WIN32
    xr_vector<CUIStatic*> m_cst_buttons;
    std::string m_cst_campaign="story_01",m_cst_name="Host",m_cst_ip="127.0.0.1",m_cst_status,m_cst_backup;
    unsigned m_cst_mode=0,m_cst_slots=4;
    int m_cst_edit=-1;
    void* m_cst_check=nullptr;
    bool m_cst_start=false;
    void CstShow();
    void CstLabels();
    void CstClick();
    void CstPoll();
    bool CstKey(int dik,EUIMessages action);
    std::string CstArgs() const;
#endif""")
edit(menu,"    delete_data(m_buttons_new_network);",
    """    delete_data(m_buttons_new_network);
#ifdef _WIN32
    if(m_cst_check)CloseHandle(m_cst_check);
    delete_data(m_cst_buttons);
#endif""")
edit(menu,"        lst.insert(where,st);",
    """        lst.insert(where,st);
        if(m_cst_buttons.empty()){
            for(unsigned i=0;i<8;++i){
                auto* item=xr_new<CUIStatic>("Button");
                item->SetWndPos(Fvector2().set(0,0));
                item->SetWndSize(Fvector2().set(m_view->GetDesiredChildWidth(),button_height));
                item->SetFont(pF);item->SetTextComplexMode(false);
                item->SetTextColor(color);item->SetTextAlignment(CGameFont::alCenter);
                item->SetVTextAlignment(valCenter);item->SetMessageTarget(this);
                item->SetWindowName("btn_cst_native");m_cst_buttons.push_back(item);
            }
        }""")
edit(menu,"    m_page = epi_main;",
    """#ifdef _WIN32
    m_cst_edit=-1;m_cst_start=false;
#endif
    m_page = epi_main;""")
edit(menu,"    return false;\n}\n\nvoid CUIMMShniaga::SendMessage",
    """#ifdef _WIN32
    for(auto* row:m_cst_buttons)if(row==st)return true;
#endif
    return false;
}

void CUIMMShniaga::SendMessage""")
edit(menu,"        m_selected = m_buttons_new_network[btn];",
    """        m_selected = m_buttons_new_network[btn];
#ifdef _WIN32
    else if(m_page==epi_cst)m_selected=m_cst_buttons[btn];
#endif""")
edit(menu,"    if(!list)return;",
    """#ifdef _WIN32
    else if(m_page==epi_cst)list=&m_cst_buttons;
#endif
    if(!list)return;""")
edit(menu,"    if(m_selected&&!xr_strcmp(\"btn_cst_coop\",m_selected->WindowName())){\n        cst_open_cooperative_menu();return;",
    """    if(m_page==epi_cst){CstClick();return;}
    if(m_selected&&!xr_strcmp("btn_cst_coop",m_selected->WindowName())){
        CstShow();return;""")
edit(menu,"    if (CUIWindow::OnKeyboardAction(dik, keyboard_action))",
    """#ifdef _WIN32
    if(CstKey(dik,keyboard_action))return true;
#endif
    if (CUIWindow::OnKeyboardAction(dik, keyboard_action))""")
edit(menu,"    if (m_start_time > Device.dwTimeContinual - m_run_time)",
    """#ifdef _WIN32
    CstPoll();
#endif
    if (m_start_time > Device.dwTimeContinual - m_run_time)""")
edit(menu,"    else if (m_page == 2)\n        return (int)m_buttons_new_network.size();",
    """    else if (m_page == 2)
        return (int)m_buttons_new_network.size();
#ifdef _WIN32
    else if(m_page==epi_cst)return static_cast<int>(m_cst_buttons.size());
#endif""")
with menu.open("a",encoding="utf-8") as f:f.write('\n#include "cst_native_page.inc"\n')
edit(gui,'#include "cst_beta_menu.inc"','#include "cst_beta_menu.inc"\n#include "cst_native_handoff.inc"')
edit(gui,'    if(argc==2&&std::wstring(argv[1])==L"--self-test")',
    '''    if(argc>=2&&(std::wstring(argv[1])==L"--native-check"||std::wstring(argv[1])==L"--native-launch")){
        int result=1;try{result=native_handoff(argc,argv);}catch(...){}
        const bool launch=std::wstring(argv[1])==L"--native-launch";
        LocalFree(argv);
        if(launch&&result)MessageBoxW(nullptr,L"Cooperative restart failed. Check campaign and server console.",L"CST",MB_OK|MB_ICONERROR);
        return result;
    }
    if(argc==2&&std::wstring(argv[1])==L"--self-test")''')
edit("src/cst_server_browser.hpp",'version="0.49.0"','version="0.50.0"')
edit("src/cst_coop_menu.cpp","0.49.0","0.50.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.49.0",','row("CLEAR SKY TOGETHER 0.50.0",')
edit(hook,"[CST 0.49.0] frame hook active:","[CST 0.50.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.49.0","0.50.0")
old=Path("ci-runtime/CST_0.49.0_README.txt")
new=old.with_name("CST_0.50.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.49.0 - Beta Stabilization","0.50.0 - Cooperative Beta",1)+"""

Cooperative Beta candidate: connection diagnostics and fresh SERVERINFO
compatibility check in the in-game cooperative page, offline
ZIP verification and beta test instructions. This is still experimental:
four gameplay slots, no dedicated world, no validated gameplay.
See COOPERATIVE_BETA_050.md. Automatic builds on pushes to the development
branch; manual workflow dispatch remains available.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.49.0","0.50.0")+
    "\n0.50.0: кандидат на бета-релиз: диагностика подключения, проверка совместимости и архива, инструкция тестирования.\n",encoding="utf-8")
copyfile("ci/COOPERATIVE_BETA_050.md","ci-runtime/COOPERATIVE_BETA_050.md")
copyfile("ci/replication_lab_wire_test.py","ci-runtime/replication_lab_wire_test.py")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
print("CST 0.50.0 Cooperative Beta candidate overlay applied")
