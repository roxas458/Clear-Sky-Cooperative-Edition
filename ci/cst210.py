"""CST 0.21.0: persistent named server sessions and native save recovery."""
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
gui=Path("src/cst_gui.cpp")
copyfile("ci/cst_persistent_world.hpp","src/cst_persistent_world.hpp")

# Existing ephemeral servers remain available for local two-window tests.
# Network GUI hosts and standalone server mode use a named persistent slot.
edit(server,'#include "cst_native_stash.hpp"','#include "cst_native_stash.hpp"\n#include "cst_persistent_world.hpp"')
edit(server,'    cst_stash::Ledger stash;',
    '    cst_persist::Disk disk;\n    cst_persist::Stash stash;')
edit(server,'    cst_checkpoint::Store checkpoint;','    cst_persist::Checkpoint checkpoint;')
edit(server,'if(argc>4) throw std::runtime_error("Usage: cst_server [IP] [PORT] [FIXED_HOST_NAME]");',
    '''if(argc>5||(argc==5&&std::string(argv[4])!="--persistent"))
            throw std::runtime_error("Usage: cst_server [IP] [PORT] [FIXED_HOST_NAME] [--persistent]");''')
edit(server,'        if(!port || port>65535) throw std::runtime_error("Invalid port");',
    '''        if(!port || port>65535) throw std::runtime_error("Invalid port");
        if(argc==5){
            // Names have already passed the fixed-host token validation.
            // Prefix avoids Windows reserved device names, e.g. CON or NUL.
            const auto directory=std::filesystem::path("cst_persistent")/("host_"+designated_host);
            world.disk.open(directory);
            std::string owner;
            if(world.disk.load("session.cst",owner)){
                if(owner!="HOST1 "+designated_host)throw std::runtime_error("Persistent host identity mismatch");
            }else if(!world.disk.save("session.cst","HOST1 "+designated_host))
                throw std::runtime_error("Cannot initialize persistent session");
            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);
        }''')
# Keep the initial version banner as the first stdout line for existing
# launch diagnostics. Persistence status is available immediately afterward.
edit(server,'        for(;;) {\n            Sock fd=accept(listener.fd,nullptr,nullptr);',
    '''        if(world.disk.enabled)std::cout<<"Persistent session: cst_persistent/host_"<<designated_host
            <<" | checkpoint="<<world.checkpoint.revision<<" | native stash items="<<world.stash.items.size()
            <<" | frozen="<<world.stash.frozen<<std::endl;
        for(;;) {
            Sock fd=accept(listener.fd,nullptr,nullptr);''')
edit(server,'    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);',
    '''    if(op=="PERSIST" && end(in)){
        return std::string("PERSIST ")+(world.disk.enabled?"ON":"OFF")+
            " disk="+(world.disk.fault?"fault":"ok")+
            " checkpoint="+std::to_string(world.checkpoint.published.empty()?0:world.checkpoint.revision)+
            " stash="+std::to_string(world.stash.items.size())+
            " uncertain="+std::to_string(world.stash.uncertain.size())+
            " frozen="+std::to_string(world.stash.frozen?1:0);
    }
    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);''')
# Persisted native stash tickets are recorded before the corresponding
# success reply. Host migration still clears all volatile live authority.
# Persistent checkpoint reset discards staging only; the last published
# save survives. The persistent wrapper handles all native stash methods.

edit(gui,'std::wstring server_ip;','std::wstring server_ip;\nbool server_persistent=false;')
edit(gui,'bool start_server(const std::wstring& bind,const std::wstring& owner){',
    'bool start_server(const std::wstring& bind,const std::wstring& owner,bool persistent=true){')
edit(gui,'if(server_ip!=bind||server_name!=owner)',
    'if(server_ip!=bind||server_name!=owner||server_persistent!=persistent)')
edit(gui,'bind+L" 27040 "+owner,CREATE_NEW_CONSOLE',
    'bind+L" 27040 "+owner+(persistent?L" --persistent":L""),CREATE_NEW_CONSOLE')
edit(gui,'server_ip=bind;server_name=owner;',
    'server_ip=bind;server_name=owner;server_persistent=persistent;')
edit(gui,'start_server(L"127.0.0.1",L"Host")','start_server(L"127.0.0.1",L"Host",false)')

# Allow the returning host to fetch its own published checkpoint too.
edit("src/cst_checkpoint_api.inc",
    '(publish ? current_self!=current_host : current_self==current_host)) return 0;',
    '(publish && current_self!=current_host)) return 0;')
edit(hook,'else Msg("[CST campaign] Only the host publishes. Guests fetch. Finish the current transfer first.");',
    'else Msg("[CST campaign] Only the host publishes. Any connected player may fetch. Finish the current transfer first.");')
edit(hook,'Msg("[CST campaign] publish <save name> | fetch | status");',
    'Msg("[CST campaign] publish <save name> | fetch | status (persistent network sessions retain the last committed save)");')

# Do not reload archived telemetry as live authority: the next engine frame
# must supply fresh positions, quests, world rows and A-Life snapshots.
edit(hook,"[CST 0.20.0] frame hook active:","[CST 0.21.0] frame hook active:")
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp",gui,*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.20.0","0.21.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire","campaign_sync_wire"):
    edit(f"tests/{name}_test.py","0.20.0","0.21.0")
p=Path("ci/dynamic_world_wire_test.py")
Path("tests/dynamic_world_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.20.0","0.21.0"),encoding="utf-8")
copyfile("ci/persistent_world_test.cpp","tests/persistent_world_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_persistent_world_test tests/persistent_world_test.cpp)\nadd_test(NAME persistent_world COMMAND cst_persistent_world_test)\n")
old=Path("ci-runtime/CST_0.20.0_README.txt")
new=old.with_name("CST_0.21.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.20.0 - Dynamic World","0.21.0 - Persistent World",1)+"""

Persistent World: GUI network host/server-only modes start a named
persistent server. Local two-window tests remain ephemeral. CLI:
  cst_server.exe <IPv4> 27040 <host_name> --persistent
Session directory relative to game root: cst_persistent/host_<host_name>.
Use the same host name to reopen the same slot. Never copy or edit an
active session directory; back it up with the game profiles when closed.
The directory has a process-held lock, a host identity record, an atomic
checksummed checkpoint record, and a durable native stash ledger.
The host explicitly saves and publishes using cst_campaign publish <name>.
Both host and guests can fetch the last committed save after reconnecting.
An interrupted upload does not replace the previous committed checkpoint.
Loading the save remains manual and copies the host's character and world;
it does not merge separate player inventories or restore a server-side AI.
Corrupt records block startup. Disk write failures reject new persistent
mutations. Checksums detect corruption, not malicious tampering.
Native stash tickets are durably recorded before granting an item or
acknowledging a transfer. Pending transfers are quarantined on restart;
any touched native stash stays frozen until a future save reconciliation
mechanism exists. Contents are preserved, not automatically granted.
The virtual inventory lab, player positions and live A-Life/quest/object
telemetry remain session-local and must be captured afresh. No automatic
save rollback, persistence across unrelated host names, or authenticated
identities. Use trusted private networks and backed-up test profiles.
For a fresh experiment, use a different host name and separate backups.
Windows build and two-PC validation remain pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.20.0","0.21.0")+
    "\n0.21.0: постоянный профиль сетевого сервера cst_persistent/host_<имя>. "
    "Опубликованное контрольное сохранение переживает перезапуск. "
    "Командный тайник записывается на диск; после перезапуска операции блокируются до сверки сохранений. "
    "Хост и гость могут получить последнюю опубликованную точку через cst_campaign fetch. "
    "Локальный тест остаётся временным. Сборка вручную.\n",encoding="utf-8")
print("CST 0.21.0 Persistent World overlay applied")
