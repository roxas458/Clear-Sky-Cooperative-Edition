"""CST 0.18.0: native shared stash, real ground deposits, integrated regression tests."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for dst in (Path("src"),root):
    copyfile("ci/cst_native_stash.hpp",dst/"cst_native_stash.hpp")
copyfile("ci/cst_native_stash_hook.inc",root/"cst_native_stash_hook.inc")

# Separate authoritative ledger, with no free initial inventory and no
# connection to the old virtual currency/cache. Existing commands unchanged.
edit(server,'#include "cst_inventory.hpp"','#include "cst_inventory.hpp"\n#include "cst_native_stash.hpp"')
edit(server,'    cst_inv::Ledger inventory;','    cst_inv::Ledger inventory;\n    cst_stash::Ledger stash;')
edit(server,'if(p.level!=level) {world.travel.changed(id);world.story',
    'if(p.level!=level) {if(!p.level.empty())world.stash.scope_changed();world.travel.changed(id);world.story')
edit(server,'if(op=="HIDE" && end(in)) {','if(op=="HIDE" && end(in)) { world.stash.scope_changed();')
edit(server,'if(id){world.travel.leave(id);world.inventory.leave(id);',
    'if(id){world.stash.leave(id);world.travel.leave(id);world.inventory.leave(id);')
edit(server,'    if(op=="INVREAD" && end(in))', '''    if(op=="NINVREAD" && end(in))return world.stash.view(id);
    if(op=="NINVACK"||op=="NINVFAIL")return world.stash.finish(id,op=="NINVACK",in);
    if(op=="NINVPUT"||op=="NINVTAKE"){
        const auto host=world.players.find(world.host);
        const auto& player=world.players.at(id);
        bool ready=false;
        if(host!=world.players.end()){
            const auto& h=host->second;
            const auto now=cst_sync::Clock::now();
            const float dx=player.x-h.x,dy=player.y-h.y,dz=player.z-h.z;
            ready=!player.level.empty()&&player.level==h.level&&player.alive&&h.alive&&
                now-player.presence_at<std::chrono::seconds(3)&&
                now-h.presence_at<std::chrono::seconds(3)&&dx*dx+dy*dy+dz*dz<=64.f;
        }
        return world.stash.begin(id,ready,op=="NINVPUT",in);
    }
    if(op=="INVREAD" && end(in))''')
# Existing single-flight asynchronous bridge channel; native transaction
# commands are validated on the server and never automatically retried.
edit(bridge,'(s!="INVREAD"&&s!="INVGROUND"&&s.rfind("INVDO ",0)!=0))return 0;',
    '''(s!="INVREAD"&&s!="INVGROUND"&&s.rfind("INVDO ",0)!=0&&
             s!="NINVREAD"&&s.rfind("NINVPUT ",0)!=0&&s.rfind("NINVTAKE ",0)!=0&&
             s.rfind("NINVACK ",0)!=0&&s.rfind("NINVFAIL ",0)!=0))return 0;''')
edit(bridge,'if(current_host!=host) { reset_zone();reset_party();checkpoint.reset();',
    'if(current_host!=host) { reset_inv();reset_zone();reset_party();checkpoint.reset();')

# Use the same native spawn packet flow as Level::spawn_item, with a unique
# ticket marker so a random pickup cannot be mistaken for confirmation.
spawn=root/"Level_network_spawn.cpp"
with spawn.open("a",encoding="utf-8") as f:
    f.write(r'''
#include "cst_native_stash.hpp"
bool cst_spawn_stash_item(CLevel& level,const char* section,const Fvector& position,
                          u32 vertex,u16 parent,const char* marker){
    if(!level.game||!level.game_configured||level.game->Type()!=eGameIDSingle||
       !section||!cst_stash::allowed(section)||
       !marker||!pSettings||!pSettings->section_exist(section)||parent==u16(-1)||
       !ai().get_level_graph()||!ai().level_graph().valid_vertex_id(vertex))return false;
    auto* entity=level.spawn_item(section,position,vertex,parent,true);
    if(!entity)return false;
    auto* item=smart_cast<CSE_ALifeInventoryItem*>(entity);
    if(!item){F_entity_Destroy(entity);return false;}
    item->m_fCondition=1.f;
    entity->set_name_replace(marker);
    NET_Packet packet;
    entity->Spawn_Write(packet,TRUE);
    level.Send(packet,net_flags(TRUE));
    F_entity_Destroy(entity);
    return true;
}
''')
edit(hook,'#include "Inventory.h"','#include "Inventory.h"\n#include "eatable_item.h"\n#include "cst_native_stash.hpp"')
# Declare outside the CST namespace; definition lives in native spawn file.
edit(hook,'#include "cst_native_stash.hpp"','#include "cst_native_stash.hpp"\nbool cst_spawn_stash_item(CLevel&,const char*,const Fvector&,u32,u16,const char*);')
edit(hook,'    void inventory_command(const char* args) {',
    '''#include "cst_native_stash_hook.inc"
    void inventory_command(const char* args) {
        if(stash_busy()){Msg("[CST inventory] Native stash transfer pending");return;}''')
edit(hook,'''        if(inv_reply(reply,sizeof(reply))>0) {
            // Print each bounded row separately to keep the console readable.''',
    '''        if(inv_reply(reply,sizeof(reply))>0&&!stash_reply(level,actor,map,reply)) {
            // Print each bounded row separately to keep the console readable.''')
edit(hook,'''        if(!inv_scan_submit||!world_role||world_role()!=2||now<next_inv_scan)return;''',
    '''        stash_frame(level,actor,map,now);
        if(!inv_scan_submit||!world_role||world_role()!=2||now<next_inv_scan)return;''')
edit(hook,'void reset_session() {reset_party_view();coop_hud.clear();',
    'void reset_session() {stash_reset();reset_party_view();coop_hud.clear();')
edit(hook,'if(inv_enabled)hud_text+=" | Inv lab";',
    'if(inv_enabled)hud_text+=" | Inv lab"+stash_hud;')
edit(hook,'if(inv_enabled)Msg("[CST] inventory lab: cst_inventory help");',
    'if(inv_enabled)Msg("[CST] inventory lab: cst_inventory help; native stash: cst_stash help");')
# New native console command, alongside the read-only lab and party HUD.
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
void cst_stash_console(const char* args){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.stash_command(args);
#endif
}
''')
con=root/"console_commands.cpp"
edit(con,'void cst_party_console(const char* args);','''void cst_stash_console(const char* args);
class CCC_CST_Stash final : public IConsole_Command {
public:
    explicit CCC_CST_Stash(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_stash_console(args);}
};
void cst_party_console(const char* args);''')
edit(con,'    CMD1(CCC_CST_Party,"cst_party");','    CMD1(CCC_CST_Party,"cst_party");\n    CMD1(CCC_CST_Stash,"cst_stash");')

# Version all generated regression fixtures. Keep previous source overlays and
# original tests unchanged for reproducibility.
edit(hook,"[CST 0.17.0] frame hook active:","[CST 0.18.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.17.0","0.18.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire"):
    edit(f"tests/{name}_test.py","0.17.0","0.18.0")
copyfile("ci/native_stash_test.cpp","tests/native_stash_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_stash_test tests/native_stash_test.cpp)\nadd_test(NAME native_stash COMMAND cst_native_stash_test)\n")
old=Path("ci-runtime/CST_0.17.0_README.txt")
new=old.with_name("CST_0.18.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.17.0 - Unified A-Life foundation","0.18.0 - Shared World Inventory",1)+"""

Native stash (experimental; existing Shared inventory lab checkbox):
  cst_stash list - view native server stash and its status
  cst_stash pack - list eligible native rucksack item IDs
  cst_stash put <local_id> - deposit one full item
  cst_stash ground - host-only eligible ground item IDs within 2.5m
  cst_stash groundput <local_id> - host-only native ground deposit
  cst_stash take <serial> - withdraw one specific server stash item

Host and guest must be alive, on the same loaded map and within 8m of
the host to initiate a transfer. No initial free items. Only full single-use
bread, bandage and medkit; excludes quest items, modified/partial items
and equipped items. The host-proximity stash is session memory only.
Deposits use native destruction and wait for object removal before credit.
Withdrawals debit the server before one marked native spawn request;
native inventory ownership and exact marker confirm the request.
No automatic retries, refunds after uncertain spawn, persistent save
transactions, arbitrary native item spawning, remote ground pickup,
or native player-to-player currency trade. Loading, map transitions,
disconnect or uncertainty freeze the session after any transfer begins.
Use backed-up isolated profiles and a fresh server for each test.
Old virtual inventory lab remains separate and cannot grant native items.
The new code and regression tests are pending manual Windows compilation
and actual two-PC gameplay validation.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.17.0","0.18.0")+
    "\n0.18.0: экспериментальный настоящий командный тайник; cst_stash help. "
    "Передача только разрешённых целых расходников, подтверждение движком, "
    "депозит предметов на земле только у хоста. "
    "Не используйте основной сейв: при загрузке, переходе или обрыве связи тайник блокируется. "
    "Сборка по-прежнему запускается вручную.\n",encoding="utf-8")
print("CST 0.18.0 shared world inventory overlay applied")
