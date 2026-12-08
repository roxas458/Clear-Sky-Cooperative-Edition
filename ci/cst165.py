"""CST 0.16.5: adaptive remote player buffering and complete isolated co-op presets."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f"{path}: expected exactly one anchor {old[:100]!r}")
    p.write_text(s.replace(old,new,1),encoding="utf-8")

server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
worker=Path("src/cst_launcher.cpp")
gui=Path("src/cst_gui.cpp")
hook=Path("upstream/src/xrGame/cst_engine_hook.hpp")

# Keep the wire layout and C ABI intact; replace only remote presentation.
remote=Path("src/remote_players.hpp")
text=remote.read_text(encoding="utf-8")
start=text.index("struct Track {")
assert text.rstrip().endswith("};\n}")
remote.write_text(text[:start].replace("#include <map>","#include <map>\n#include <deque>")+
    Path("ci/cst_player_buffer.inc").read_text(encoding="utf-8")+"\n}\n",encoding="utf-8")

# A single atomic pose update + state response halves positional round trips.
# Keep legacy POS/POSE/STATE/STATE2 commands unchanged.
src=server.read_text(encoding="utf-8")
a=src.index('    if((op=="STATE" || op=="STATE2") && end(in)) {')
b=src.index('    if(op=="WPACK")',a)
block=src[a:b]
assert block.strip().endswith("}")
body=block.split("\n",1)[1].rsplit("    }",1)[0].replace('if(op=="STATE2")','if(detailed)')
src=src[:a]+'    if((op=="STATE" || op=="STATE2") && end(in)) return state_line(op=="STATE2");\n'+src[b:]
anchor='std::string process(unsigned& id, const std::string& line) {'
assert src.count(anchor)==1
src=src.replace(anchor,"std::string state_line(bool detailed) {\n"+body+"}\n"+anchor)
server.write_text(src,encoding="utf-8")
edit(server,'    if(op=="POS" || op=="POSE") {','''    const bool combined=op=="POSSTATE"||op=="POSESTATE";
    if(combined)op=op=="POSESTATE"?"POSE":"POS";
    if(op=="POS" || op=="POSE") {''')
edit(server,'return op=="POSE"?"OK POSE":"OK POS";','if(combined)return state_line(true); return op=="POSE"?"OK POSE":"OK POS";')

edit("src/net.hpp","#include <sys/socket.h>","#include <sys/socket.h>\n#include <netinet/tcp.h>")
edit("src/net.hpp","inline sockaddr_in endpoint(",'''inline void low_latency(Sock fd) {
    int yes=1;
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&yes),sizeof(yes));
}
inline sockaddr_in endpoint(''')
edit(server,"    Socket sock(fd); unsigned id=0;","    Socket sock(fd); low_latency(fd); unsigned id=0;")
edit(bridge,'        std::string reply;\n        if(!exchange(s.fd,"JOIN "+name,reply))',
    '        low_latency(s.fd);\n        std::string reply;\n        if(!exchange(s.fd,"JOIN "+name,reply))')
edit(bridge,'''            if(!p.empty()&&(!exchange(s.fd,p,reply)||(reply!="OK POS"&&reply!="OK POSE"))) { report("ERROR position"); return; }
            if(!exchange(s.fd,"STATE2",reply) || reply.rfind("STATE ",0)!=0) { report("ERROR state"); return; }''',
    '''            std::string motion="STATE2";
            if(p.rfind("POSE ",0)==0)motion="POSESTATE"+p.substr(4);
            else if(p.rfind("POS ",0)==0)motion="POSSTATE"+p.substr(3);
            if(!exchange(s.fd,motion,reply)||reply.rfind("STATE ",0)!=0){report("ERROR state");return;}''')
# Protocol is strict request/response; no unsolicited replies. Read chunks
# instead of making a select/recv syscall for every byte of a world snapshot.
edit(bridge,'''        char c; int n=recv(s,&c,1,0);
        if(n<0 && would_block()) continue;
        if(n!=1) return false;
        if(c=='\\n') return true;
        if(c!='\\r') reply+=c;''',
    '''        char chunk[4096];
        int n=recv(s,chunk,sizeof(chunk),0);
        if(n<0&&would_block())continue;
        if(n<=0)return false;
        for(int i=0;i<n;++i){
            const char c=chunk[i];
            if(c=='\\n')return i==n-1;
            if(c!='\\r'){
                if(reply.size()+1>=cst::world_capacity)return false;
                reply+=c;
            }
        }''')
edit(bridge,'wake.wait_for(l,milliseconds(100),[]{return stop.load();});','wake.wait_for(l,milliseconds(35),[]{return stop.load();});')
# Stagger initially simultaneous heavy polls to reduce burst latency.
for name,offset in (("coop",80),("inv",160),("inter",240),("story",320),("zone",400)):
    p=bridge.read_text(encoding="utf-8")
    anchor=f"auto next_{name}=Clock::now();"
    if p.count(anchor)==1:
        edit(bridge,anchor,f"auto next_{name}=Clock::now()+milliseconds({offset});")
edit(hook,"next=now+std::chrono::milliseconds(100);","next=now+std::chrono::milliseconds(50);")
edit(hook,"        if(motion>6) motion=0;","        if(motion>6) motion=0;\n        if(motion==3)motion=2; // run/sprint share the same verified leg cycle")

# All multiplayer GUI modes now use the isolated co-op profiles. Local
# experiments may also be tried over a trusted LAN; single player is unchanged.
edit(worker,'''        if(isolated_lan&&(life_sync||health_sync||host_idle||busy_sync||zone_reconcile||doors||inventory_lab||living))
            throw std::runtime_error("Этот эксперимент пока доступен только на одном компьютере");''',
    '''        if(native_npc)living=false; // native reconciliation and visual clones conflict''')
edit(worker,"if(zone_reconcile&&!local)throw","if(zone_reconcile&&!local&&!isolated_lan)throw")
edit(gui,"bool isolated_lan=m==5||m==6;bool multi=m<=2||isolated_lan;",
    "bool isolated_lan=m==0||m==1||m==5||m==6;bool multi=m<=2||isolated_lan;")
edit(gui,"const bool isolated_lan=m==5||m==6;",
    "const bool isolated_lan=m==0||m==1||m==5||m==6;")
edit(gui,'''    for(HWND w:{world,interact,native_npc})EnableWindow(w,local||isolated_lan);
    for(HWND w:{npc,inv,doors,idle,health,life,busy,zone})EnableWindow(w,local);
    if(!local)EnableWindow(doors,FALSE);''',
    '''    for(HWND w:{world,npc,inv,interact,doors,native_npc,idle,health,life,busy,zone})EnableWindow(w,multi);''')
for flag in ("inv","idle","health","life","busy","zone"):
    edit(gui,f"if(local&&checked({flag}))",f"if((local||isolated_lan)&&checked({flag}))")
edit(gui,"if(local&&checked(interact)&&checked(doors))","if((local||isolated_lan)&&checked(interact)&&checked(doors))")
edit(gui,"if(local&&checked(npc)&&!checked(native_npc))",
    "if((local||isolated_lan)&&checked(npc)&&!checked(native_npc)&&!checked(idle)&&!checked(health)&&!checked(life)&&!checked(busy))")
edit(gui,"set(visual,true);set(world,true);set(interact,true);",
    '''set(visual,true);set(world,true);set(interact,true);
        for(HWND w:{inv,doors,native_npc,idle,health,life,busy,zone})set(w,true);
        set(npc,false); // native NPC mode takes precedence over render-only duplicates''')
# Preserve explicit opt-outs and make conflicting choices visible rather than
# letting checked previews be silently ignored.
edit(gui,"void refresh_mode(){",'''void update_dependencies(){
    const int m=selected();const bool multi=m<=2||m==5||m==6;
    const bool native=checked(native_npc)||checked(idle)||checked(health)||checked(life)||checked(busy);
    if(native)set(npc,false);
    EnableWindow(npc,multi&&!native);
    if(!checked(interact))set(doors,false);
    EnableWindow(doors,multi&&checked(interact));
}
void refresh_mode(){''')
edit(gui,'    SetWindowTextW(ip,L"127.0.0.1");','    SetWindowTextW(ip,L"127.0.0.1");\n    update_dependencies();')
edit(gui,"        if(LOWORD(wp)==PLAY)",'''        if(LOWORD(wp)==NATIVE_NPC||LOWORD(wp)==IDLE||LOWORD(wp)==HEALTH||LOWORD(wp)==LIFE||LOWORD(wp)==BUSY||LOWORD(wp)==INTERACT)update_dependencies();
        if(LOWORD(wp)==PLAY)''')

for path in ("CMakeLists.txt",server,worker,gui,hook,*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.4","0.16.5")
edit("tests/checkpoint_test.py",'b"0.16.4"','b"0.16.5"')
# The mock server must speak the same combined protocol as the real bridge.
# Keep the delayed WORLD response and assert that HIDE precedes the new pose.
edit("tests/zone_wire_test.py",'''                expect("POS marsh 1 0 0")
                reply("OK POS")
                expect("STATE2")''',
    '''                expect("POSSTATE marsh 1 0 0")''')
edit("tests/zone_wire_test.py",'''                expect("POS marsh 2 0 0")
                reply("OK POS")''',
    '''                expect("POSSTATE marsh 2 0 0")
                reply("STATE 1")''')
# Rework timing assertions only: the new presentation deliberately lags
# received poses; retain parser, identity, removal, timeout, teleport tests.
edit("tests/remote_test.cpp",'rp.visible("marsh",1.16)','rp.visible("marsh",1.26)')
edit("tests/remote_test.cpp",'''CHECK(std::abs(players.visible("marsh",2.06)[0].x-3)<.001); CHECK(players.visible("marsh",2.2)[0].x==5);''',
    '''auto delayed=players.visible("marsh",2.06)[0].x; CHECK(delayed>1&&delayed<5); CHECK(players.visible("marsh",2.29)[0].x==5);''')
copyfile("ci/player_buffer_test.cpp","tests/player_buffer_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_player_buffer_test tests/player_buffer_test.cpp)\nadd_test(NAME player_buffer COMMAND cst_player_buffer_test)\n")
edit("tests/launcher_ru_test.py",'''    for m in (5,6):
        u.SendMessageW(mode,0x14e,m,0)
        u.SendMessageW(window,0x111,100+(1<<16),mode)
        # World/interaction/native position available, high-risk options local only.
        for code in (104,107,109,115):
            assert u.IsWindowEnabled(u.GetDlgItem(window,code)),(m,code)
        for code in (105,106,108,110,111,112,113,114):
            assert not u.IsWindowEnabled(u.GetDlgItem(window,code)),(m,code)''',
    '''    for m in (0,1,2,5,6):
        u.SendMessageW(mode,0x14e,m,0)
        u.SendMessageW(window,0x111,100+(1<<16),mode)
        for code in (103,104,106,107,108,109,110,111,112,113,114,115):
            control=u.GetDlgItem(window,code)
            assert u.IsWindowEnabled(control),(m,code)
            assert u.SendMessageW(control,0xF0,0,0)==1,(m,code)
        preview=u.GetDlgItem(window,105)
        assert not u.IsWindowEnabled(preview)
        assert u.SendMessageW(preview,0xF0,0,0)==0''')
# Keep old LAN regression coverage except the restrictions intentionally changed.
p=Path("ci/lan_profile_test.py")
s=p.read_text(encoding="utf-8")
old='''    for flag in ("--host-idle","--npc-health","--npc-life","--npc-busy",
                 "--zone-reconcile","--doors","--inventory","--living"):
        run("guest",ip,"--isolated-lan","--prepare",flag,ok=False)'''
assert s.count(old)==1
s=s.replace(old,'''    for flag in ("--host-idle","--npc-health","--npc-life","--npc-busy",
                 "--zone-reconcile","--doors","--inventory","--living"):
        run("guest",ip,"--isolated-lan","--prepare",flag)
        run("guest",ip,"--prepare",flag,ok=False)
    run("guest",ip,"--isolated-lan","--prepare","--world","--interactions",
        "--doors","--inventory","--native-npc","--host-idle","--npc-health",
        "--npc-life","--npc-busy","--zone-reconcile","--party-travel")''')
Path("tests/lan_profile_test.py").write_text(s,encoding="utf-8")

readme=Path("ci-runtime/CST_0.16.4_README.txt")
out=readme.with_name("CST_0.16.5_README.txt")
out.write_text(readme.read_text(encoding="utf-8").replace("0.16.4 - Isolated LAN tests","0.16.5 - Smooth co-op",1)+"""

0.16.5: player positions use an adaptive buffered timeline (140-650 ms),
shortest-arc rotation and no unbounded extrapolation. Map/model/identity
changes and large discontinuities reset the buffer. Game pose sampling
targets 20 Hz; actual network cadence depends on RTT and auxiliary RPCs.
POSESTATE/POSSTATE combine update and snapshot atomically. Legacy raw
commands and DLL ABI remain unchanged. Clients and server must match versions.

All multiplayer GUI modes now default to isolated test profiles and enable
all compatible co-op options. Native NPC sync takes precedence over visual
NPC clones. Every experimental option remains individually configurable.
Host/Join and the previous LAN modes use lan_host/lan_guest; local two-window
tests use host/guest. Single player keeps the original profile. Existing
saves are never moved or overwritten automatically. Back up profiles before
using the full preset; if unstable disable the experimental NPC mutations,
door correction and offline reconciliation first. These remain experimental,
not proven gameplay synchronization. Only trusted private networks.
""",encoding="utf-8")
readme.unlink()
quick=Path("ci-runtime/CST_README.txt")
quick.write_text(quick.read_text(encoding="utf-8").replace("0.16.4","0.16.5")+
    "\n0.16.5: все совместимые галочки включены автоматически в сетевых режимах. "
    "Создать игру / Подключиться теперь используют отдельные LAN-профили. "
    "Визуальные копии NPC отключены, пока включено управление настоящими NPC. "
    "При нестабильности отключайте экспериментальные функции по отдельности. "
    "Сделайте резервную копию сохранений.\n",encoding="utf-8")
print("CST 0.16.5 adaptive smoothing and full co-op preset applied")
