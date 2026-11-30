"""CST 0.13.0: server-owned experimental cache, trade and real ground-item telemetry."""
from pathlib import Path
import shutil

def edit(path, replacements):
    p=Path(path)
    s=p.read_text(encoding="utf-8")
    for old,new in replacements:
        if s.count(old)!=1:
            raise RuntimeError(f"{path}: expected one anchor, found {s.count(old)}: {old[:100]}")
        s=s.replace(old,new,1)
    p.write_text(s,encoding="utf-8")

shutil.copyfile("ci/cst_inventory.hpp","src/cst_inventory.hpp")
edit("CMakeLists.txt",[("VERSION 0.12.0","VERSION 0.13.0")])
edit("src/server.cpp",[
    ('#include "cst_session.hpp"','#include "cst_session.hpp"\n#include "cst_inventory.hpp"'),
    ('    cst_sync::Session coop;','    cst_sync::Session coop;\n    cst_inv::Ledger inventory;'),
    ('id=world.next++; world.players.emplace(id,Player{name});','id=world.next++; world.players.emplace(id,Player{name}); world.inventory.join(id);'),
    ('world.coop.remove(id); world.players.erase(id);','if(id)world.inventory.leave(id); world.coop.remove(id); world.players.erase(id);'),
    ('if(id==world.host&&!p.level.empty())world.alife.host_changed();','if(id==world.host&&!p.level.empty()){world.alife.host_changed();world.inventory.clear_ground();}'),
    ('if(id==world.host&&!world.players.at(id).level.empty())world.alife.host_changed();','if(id==world.host&&!world.players.at(id).level.empty()){world.alife.host_changed();world.inventory.clear_ground();}'),
    ('    if(op=="COOPREAD" && end(in))','''    if(op=="INVREAD" && end(in)) return world.inventory.view(id);
    if(op=="INVGROUND" && end(in)) return world.inventory.ground_view(world.host,world.players.at(id).level);
    if(op=="INVSCAN") return world.inventory.scan(id,world.host,world.players.at(id).level,in);
    if(op=="INVDO") {
        if(world.players.at(id).level.empty()) return "ERR load_level";
        return world.inventory.act(id,world.host,in,[&](unsigned a,unsigned b){
            auto ia=world.players.find(a),ib=world.players.find(b);
            if(ia==world.players.end()||ib==world.players.end())return false;
            const auto& p=ia->second;const auto& q=ib->second;
            if(p.level.empty()||p.level!=q.level)return false;
            const float dx=p.x-q.x,dy=p.y-q.y,dz=p.z-q.z;
            return dx*dx+dy*dy+dz*dz<=64.f;
        });
    }
    if(op=="COOPREAD" && end(in))'''),
    ("Clear Sky Together 0.12.0 |","Clear Sky Together 0.13.0 |"),
])
edit("src/bridge.h",[
    ('CST_API void cst_stop();','''// Single-flight asynchronous inventory command. No automatic mutation retries.
CST_API int cst_inventory_request(const char* command);
CST_API int cst_inventory_reply(char* output,unsigned capacity);
CST_API int cst_inventory_scan(const char* scan);
CST_API void cst_stop();'''),
])
edit("src/bridge.cpp",[
    ('void reset_coop() {coop_pending.clear();','''std::string inv_pending,inv_result,inv_scan;
bool inv_busy=false;
uint64_t inv_generation=0;
void reset_inv() {
    if(inv_busy||!inv_pending.empty())inv_result="ERR interrupted_read_list_before_retry";
    inv_pending.clear();inv_scan.clear();inv_busy=false;++inv_generation;
}
void reset_coop() {reset_inv();coop_pending.clear();'''),
    ('            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});','''            std::string inv_cmd,ground_scan;uint64_t inventory_generation=0;
            {std::lock_guard<std::mutex> l(data);
                inventory_generation=inv_generation;
                inv_cmd.swap(inv_pending);ground_scan.swap(inv_scan);
                if(!inv_cmd.empty())inv_busy=true;
            }
            if(!inv_cmd.empty()){
                if(!exchange(s.fd,inv_cmd,reply)){report("ERROR inventory exchange");return;}
                std::lock_guard<std::mutex> l(data);
                if(inv_generation==inventory_generation){inv_result=reply;inv_busy=false;}
            }
            if(!ground_scan.empty()&&self==host){
                if(!exchange(s.fd,ground_scan,reply)){report("ERROR inventory scan");return;}
            }
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(100),[]{return stop.load();});'''),
])
with Path("src/bridge.cpp").open("a",encoding="utf-8") as f:
    f.write("""
int cst_inventory_request(const char* command){
    try{
        if(!command||stop)return 0;std::string s(command);
        if(s.size()>256||s.find_first_of("\\\\r\\\\n|")!=std::string::npos||
            (s!="INVREAD"&&s!="INVGROUND"&&s.rfind("INVDO ",0)!=0))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||inv_busy||!inv_pending.empty()||!inv_result.empty())return 0;
        inv_pending=std::move(s);wake.notify_all();return 1;
    }catch(...){return 0;}
}
int cst_inventory_reply(char* output,unsigned capacity){
    try{
        std::lock_guard<std::mutex> l(data);
        if(!output||!capacity)return -1;
        if(inv_result.empty()){output[0]=0;return 0;}
        auto n=copy_world(inv_result,output,capacity);if(n>=0)inv_result.clear();return n;
    }catch(...){return -1;}
}
int cst_inventory_scan(const char* scan){
    try{
        if(!scan||stop)return 0;std::string s(scan);
        if(s.size()>8192||s.rfind("INVSCAN ",0)!=0||s.find_first_of("\\\\r\\\\n|")!=std::string::npos)return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host)return 0;
        inv_scan=std::move(s);return 1;
    }catch(...){return 0;}
}
""")
# C++ literals emitted by the Python triple-quoted block use real escaped CR/LF.
p=Path("src/bridge.cpp")
s=p.read_text(encoding="utf-8")
s=s.replace('find_first_of("\\\\r\\\\n|")','find_first_of("\\r\\n|")')
p.write_text(s,encoding="utf-8")

hook="upstream/src/xrGame/cst_engine_hook.hpp"
edit(hook,[
    ('[CST 0.12.0] frame hook active:','[CST 0.13.0] frame hook active:'),
    ('    std::string hud_text;','''    std::string hud_text;
    WorldSubmit inv_request=nullptr,inv_scan_submit=nullptr;
    Status inv_reply=nullptr;
    bool inv_enabled=false;
    std::chrono::steady_clock::time_point next_inv_scan{};
    void inventory_command(const char* args) {
        if(!inv_enabled||!inv_request){Msg("[CST inventory] Start an INVENTORY test profile and load a level first.");return;}
        std::string command=args?args:"";
        if(command.empty()||command=="help"){
            Msg("[CST inventory] Experimental cache ONLY; does not change native inventory.");
            Msg("[CST inventory] list | ground | <revision> take <item> <count> | <revision> put <item> <count>");
            Msg("[CST inventory] <revision> offer <player_id> <item> <count> <test_credits> | <revision> accept <offer_id> | <revision> cancel <offer_id>");
            return;
        }
        if(command=="list")command="INVREAD";
        else if(command=="ground")command="INVGROUND";
        else {
            if(command.size()>240||command.find_first_of("\\r\\n|")!=std::string::npos||
               command.empty()||command[0]<'0'||command[0]>'9'){Msg("[CST inventory] Invalid command; use cst_inventory help");return;}
            command="INVDO "+command;
        }
        Msg(inv_request(command.c_str())?"[CST inventory] Request queued":"[CST inventory] Not connected or previous request pending; use list again");
    }
    void inventory_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!inv_enabled||!inv_reply)return;
        char reply[8192]{};
        if(inv_reply(reply,sizeof(reply))>0) {
            // Print each bounded row separately to keep the console readable.
            std::istringstream input(reply);std::string row;
            while(std::getline(input,row,'|'))Msg("[CST inventory] %s",row.c_str());
        }
        if(!inv_scan_submit||!world_role||world_role()!=2||now<next_inv_scan)return;
        next_inv_scan=now+std::chrono::seconds(1);
        struct Entry {unsigned id;std::string section;Fvector pos;float condition,distance;};
        std::vector<Entry> rows;
        const auto origin=actor.Position();
        for(u32 i=0;i<level.Objects.o_count();++i){
            auto* object=level.Objects.o_get_by_iterator(i);
            auto* item=smart_cast<CInventoryItem*>(object);
            if(!item||object->H_Parent()||object->GetTmpPreDestroy()||object->ID()==u16(-1)||!item->CanTake())continue;
            const auto p=object->Position();
            const auto d=p.distance_to_sqr(origin);
            if(!std::isfinite(d)||d>50.f*50.f)continue;
            const auto section=object->cNameSect();
            if(!section.c_str()||!cst_sync::token(section.c_str()))continue;
            rows.push_back({unsigned(object->ID())+1,section.c_str(),p,normalized(item->GetCondition()),d});
        }
        std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
        if(rows.size()>32)rows.resize(32);
        std::ostringstream scan;scan.imbue(std::locale::classic());
        scan<<"INVSCAN "<<map<<' '<<rows.size();
        for(const auto& row:rows)scan<<' '<<row.id<<' '<<row.section<<' '<<row.pos.x<<' '<<row.pos.y<<' '<<row.pos.z<<' '<<row.condition;
        inv_scan_submit(scan.str().c_str());
    }'''),
    ('coop_submit=nullptr; coop_read=nullptr; clock_sync=false; weather_sync=false;','coop_submit=nullptr; coop_read=nullptr; clock_sync=false; weather_sync=false; inv_request=nullptr; inv_scan_submit=nullptr; inv_reply=nullptr; inv_enabled=false; next_inv_scan={};'),
    ('        Msg("[CST] network bridge started");','''        inv_request=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_inventory_request"));
        inv_scan_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_inventory_scan"));
        inv_reply=reinterpret_cast<Status>(GetProcAddress(module,"cst_inventory_reply"));
        inv_enabled=env("CST_SHARED_INVENTORY")=="1";
        if(inv_enabled)Msg("[CST] inventory lab: cst_inventory help");
        Msg("[CST] network bridge started");'''),
    ('        session_frame(level,*actor,map.c_str(),now);','        session_frame(level,*actor,map.c_str(),now);\n        inventory_frame(level,*actor,map.c_str(),now);'),
    ('hud_text+=coop_hud+npc_hud;','hud_text+=coop_hud+npc_hud; if(inv_enabled)hud_text+=" | Inv lab";'),
    ('inline void render() { hook.render_labels(); }','inline void render() { hook.render_labels(); }\ninline void inventory_command(const char* args) { hook.inventory_command(args); }'),
    ('inline void render() {} }','inline void render() {} inline void inventory_command(const char*) {} }'),
])
# Hook methods above are in a struct; expose command via a function in Level.cpp,
# not a second copy of the hook instance in console_commands.cpp.
level=Path("upstream/src/xrGame/Level.cpp")
with level.open("a",encoding="utf-8") as f:
    f.write("\nvoid cst_inventory_console(const char* args) { cst_engine::inventory_command(args); }\n")
edit("upstream/src/xrGame/console_commands.cpp",[
    ("void CCC_RegisterCommands()\n{","""void cst_inventory_console(const char* args);
class CCC_CST_Inventory final:public IConsole_Command {
public:
    explicit CCC_CST_Inventory(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;}
    void Execute(pcstr args) override {cst_inventory_console(args);}
};
void CCC_RegisterCommands()
{"""),
    ('    CMD1(CCC_MemStats, "stat_memory");','    CMD1(CCC_MemStats, "stat_memory");\n    CMD1(CCC_CST_Inventory, "cst_inventory");'),
])
edit("src/cst_launcher.cpp",[
    ("[CST 0.12.0]","[CST 0.13.0]"),
    ("[--living]","[--living] [--inventory]"),
    ("living=false;","living=false, inventory_lab=false;"),
    ('else if(arg==L"--living") {world=true;living=true;}','else if(arg==L"--living") {world=true;living=true;}\n            else if(arg==L"--inventory") {world=true;inventory_lab=true;}'),
    ('setvar(L"CST_HUD",L"1");','setvar(L"CST_SHARED_INVENTORY",inventory_lab?L"1":L"0");setvar(L"CST_HUD",L"1");'),
])
edit("tests/session_test.py",[("Clear Sky Together 0.12.0","Clear Sky Together 0.13.0")])
edit("tests/living_wire_test.py",[("Clear Sky Together 0.12.0","Clear Sky Together 0.13.0")])
shutil.copyfile("ci/inventory_test.py","tests/inventory_test.py")
runtime=Path("ci-runtime")
for role in ("HOST","GUEST"):
    source=(runtime/f"CST_LOCAL_{role}_WORLD.cmd").read_bytes()
    if source.count(b"--world")!=1:raise RuntimeError("WORLD launcher anchor")
    (runtime/f"CST_LOCAL_{role}_INVENTORY.cmd").write_bytes(source.replace(b"--world",b"--inventory"))
readme=runtime/"CST_0.12.0_README.txt"
s=readme.read_text(encoding="utf-8")
s+="""

0.13.0 Shared Inventory: experimental server-only supply cache with finite items,
virtual credits, escrow offers, accept/cancel, revision checks and disconnect
refunds. This is separate from original game inventory and money. No native
items are removed, spawned or exchanged; no persistence across server restart.
Use CST_LOCAL_HOST_INVENTORY.cmd and CST_LOCAL_GUEST_INVENTORY.cmd.
Load both on marsh and stand within 8m. Open the in-game console (~).
cst_inventory list -> INV revision self=ID credits=100, C cache, B bag, O offers.
Example only: cst_inventory 3 take bread 1 (replace 3 with current revision).
Then list again; cst_inventory <revision> offer <other ID> bread 1 5.
Other player lists and runs cst_inventory <revision> accept <offer ID>.
Use put, cancel and list as needed. Stale revision requires list, not retrying blindly.
On disconnect all virtual items return to cache. Offers expire after 60 seconds.
cst_inventory ground lists up to 32 actual loose items scanned by the host within
50m with section, position and condition. Read-only, same-map, short-lived
catalogue; no native pickup sync yet. No original save changes caused by
inventory commands. Local isolated WORLD test settings remain enabled.
"""
(runtime/"CST_0.13.0_README.txt").write_text(s,encoding="utf-8")
readme.unlink()
print("CST 0.13.0 inventory lab overlay applied")
