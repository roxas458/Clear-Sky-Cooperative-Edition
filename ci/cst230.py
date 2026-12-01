"""CST 0.23.0: native main/pause menu, team and campaign panels, HUD modes."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
menu=root/"MainMenu.cpp"
for folder in (Path("src"),root):
    copyfile("ci/cst_native_ui.hpp",folder/"cst_native_ui.hpp")
edit(hook,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_native_ui.hpp"')
edit(hook,'    void render_labels(){',Path("ci/cst_native_menu.inc").read_text(encoding="utf-8")+'\n    void render_labels(){')
edit(hook,'        if(Device.IsAnselActive||env("CST_HUD")!="1"||',
    '        if(native_panel.hud==cst_native_ui::Hud::Hidden||Device.IsAnselActive||env("CST_HUD")!="1"||')
edit(hook,'        if(!hud_text.empty()){\n            std::string line;',
    '''        if(native_panel.hud==cst_native_ui::Hud::Compact){
            font->Out(16.f,y,"%s",party_view.self?"CST | Online | F9 in pause menu":"CST | Waiting | F9 in pause menu");
            y+=24.f;
        }else if(!hud_text.empty()){
            std::string line;''')
# Menu calls into the same hook in Level.cpp; Linux and 32-bit remain untouched.
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
bool cst_native_menu_key(int key){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    return cst_engine::hook.native_key(key);
#else
    return false;
#endif
}
void cst_native_menu_close(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.native_close();
#endif
}
void cst_native_menu_draw(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.native_draw();
#endif
}
''')
edit(menu,'void CMainMenu::IR_OnKeyboardPress(int dik)\n{\n    if (!IsActive())\n        return;',
    '''bool cst_native_menu_key(int key);
void cst_native_menu_close();
void cst_native_menu_draw();
void CMainMenu::IR_OnKeyboardPress(int dik)
{
    if (!IsActive())
        return;
    if (!Console->bVisible){
        int key=-1;
        switch(dik){
        case SDL_SCANCODE_F9: key=0;break;
        case SDL_SCANCODE_ESCAPE: key=1;break;
        case SDL_SCANCODE_LEFT: key=2;break;
        case SDL_SCANCODE_RIGHT: key=3;break;
        case SDL_SCANCODE_RETURN: key=4;break;
        case SDL_SCANCODE_R: key=5;break;
        case SDL_SCANCODE_U: key=6;break;
        }
        if(key>=0&&cst_native_menu_key(key))return;
    }''')
# Declaration before Activate is needed independently of the keyboard method.
edit(menu,'void CMainMenu::Activate(bool bActivate)','void cst_native_menu_close();\nvoid CMainMenu::Activate(bool bActivate)')
edit(menu,'        m_deactivated_frame = Device.dwFrame;','        cst_native_menu_close();\n        m_deactivated_frame = Device.dwFrame;')
# Draw in whichever pass owns the normal menu, never twice or in save screenshots.
edit(menu,'        DoRenderDialogs();\n        UI().RenderFont();','        DoRenderDialogs();\n        UI().RenderFont();\n        cst_native_menu_draw();',2)
# Existing ABI and protocol remain unchanged; only the build identity advances.
edit(hook,"[CST 0.22.0] frame hook active:","[CST 0.23.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire")
]):
    edit(path,"0.22.0","0.23.0")
p=Path("ci/netopt_wire_test.py")
s=p.read_text(encoding="utf-8")
if s.count("0.22.0")!=1:raise RuntimeError("Unexpected network test version")
Path("tests/netopt_wire_test.py").write_text(s.replace("0.22.0","0.23.0"),encoding="utf-8")
copyfile("ci/native_ui_test.cpp","tests/native_ui_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_ui_test tests/native_ui_test.cpp)\nadd_test(NAME native_interface COMMAND cst_native_ui_test)\n")
old=Path("ci-runtime/CST_0.22.0_README.txt")
new=old.with_name("CST_0.23.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.22.0 - Network Optimization","0.23.0 - Native Interface",1)+"""

Native Interface (experimental, Windows x64): press F9 in the original
main or pause menu. Left/Right selects Session, Team, Campaign,
Checkpoint, Network or Display; Esc or F9 closes the panel. Campaign
R/U delegates to existing ready/unready validation; Checkpoint Enter
twice calls the existing fetch handler. Check the real status and use
the original Load Game screen after a successful download. The host
publishes an existing named save using the existing campaign command.
The Display page cycles the CST HUD between compact, full and hidden.
No second connection, automatic save loading or automatic quest changes.
Host/Join and server creation still use CST_LAUNCHER.exe to preserve
isolated profiles; connection activates after loading a level. Menu is
keyboard-driven and uses the existing game font with ASCII English text.
The original menu remains available; this is not a new mouse-driven lobby.
Windows compilation, render/input testing, and two-PC validation pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.22.0","0.23.0")+
    "\n0.23.0: F9 в главном меню/паузе, стрелки влево/вправо — страницы, Esc — выход. "
    "Команда, сюжет, контрольная точка, сеть, режим HUD. R/U — готовность, Enter дважды — получение "
    "контрольной точки, загрузка вручную. Создание/подключение через лаунчер. Интерфейс пока на английском. "
    "Сборка вручную; тестирование в игре не проводилось.\n",encoding="utf-8")
print("CST 0.23.0 Native Interface overlay applied")
