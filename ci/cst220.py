"""CST 0.22.0: negotiated snapshot reuse, fair bulk scheduling, network metrics."""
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
worker=Path("src/cst_launcher.cpp")
copyfile("ci/cst_netopt.hpp","src/cst_netopt.hpp")

# The original unwrapped commands remain unchanged, including all mutation,
# movement, and checkpoint commands. A cache is owned by a single socket.
edit(server,'#include "net.hpp"','#include "net.hpp"\n#include "cst_netopt.hpp"')
edit(server,'while(reader.read(fd,line,cst::wire_capacity)) if(!send_line(fd,process(id,line))) break;',
    '''cst_netopt::Cache cache;
        bool negotiated=false;
        while(reader.read(fd,line,cst::wire_capacity)){
            std::string reply;
            if(id&&line=="NETCAPS"){
                cache.clear();negotiated=true;reply="NETCAPS 1";
            }else if(id&&line.rfind("NETREAD ",0)==0){
                const auto cmd=line.substr(8);const int index=cst_netopt::index(cmd);
                if(!negotiated||index<0)reply="ERR invalid_netread";
                else reply=cache.encode(index,process(id,cmd));
            }else reply=process(id,line);
            if(!send_line(fd,reply))break;
        }''')

edit(bridge,'#include "net.hpp"','#include "net.hpp"\n#include "cst_netopt.hpp"\n#include <cstdlib>')
edit(bridge,'bool exchange(Sock s, const std::string& cmd, std::string& reply) {',
    'bool exchange_raw(Sock s, const std::string& cmd, std::string& reply) {')
# Insert before the historical travel/checkpoint helper includes.
p=bridge;s=p.read_text(encoding="utf-8")
a=s.index("bool exchange_raw(")
b=s.index("\n}\n",a)+3
s=s[:b]+r'''
// Only the network worker owns this cache. Clear it on every new socket.
thread_local cst_netopt::Cache net_cache;
thread_local bool net_negotiated=false;
std::atomic<bool> net_active{false};
std::atomic<uint64_t> net_sent{0},net_received{0},net_saved{0},net_hits{0},
    net_requests{0},net_pose_rtt_us{0};
void net_reset(){
    net_cache.clear();net_negotiated=false;net_active=false;
    net_sent=0;net_received=0;net_saved=0;net_hits=0;net_requests=0;net_pose_rtt_us=0;
}
bool exchange(Sock s,const std::string& command,std::string& reply){
    const int index=net_negotiated?cst_netopt::index(command):-1;
    const auto wire=index<0?command:"NETREAD "+command;
    const auto started=Clock::now();
    if(!exchange_raw(s,wire,reply))return false;
    net_sent.fetch_add(wire.size()+1,std::memory_order_relaxed);
    net_received.fetch_add(reply.size()+1,std::memory_order_relaxed);
    net_requests.fetch_add(1,std::memory_order_relaxed);
    if(command=="STATE2"||command=="STATE3"||command.rfind("POSEPROFILE ",0)==0||
       command.rfind("POSESTATE ",0)==0||command.rfind("POSSTATE ",0)==0){
        const auto us=std::max<int64_t>(1,duration_cast<microseconds>(Clock::now()-started).count());
        net_pose_rtt_us.store(cst_netopt::update_rtt(net_pose_rtt_us.load(),uint64_t(us)));
    }
    if(index>=0){
        const bool same=reply=="NETSAME";
        if(!net_cache.decode(index,reply))return false; // never invent a baseline
        if(same){
            net_hits.fetch_add(1,std::memory_order_relaxed);
            if(reply.size()>7)net_saved.fetch_add(reply.size()-7,std::memory_order_relaxed);
        }
    }
    return true;
}
'''+s[b:]
p.write_text(s,encoding="utf-8")
edit(bridge,'void session(std::string ip, unsigned port, std::string name) {\n    try {',
    '''void session(std::string ip, unsigned port, std::string name) {
    net_reset();
    struct NetActiveScope { ~NetActiveScope(){net_active=false;} } active_scope;
    try {''')
edit(bridge,'        report(reply);\n','''        report(reply);
        const char* optimization=std::getenv("CST_NET_OPT");
        if(optimization&&std::string(optimization)=="1"){
            if(!exchange(s.fd,"NETCAPS",reply)){report("ERROR network capabilities");return;}
            net_negotiated=reply=="NETCAPS 1";net_active=net_negotiated;
        }
''')
# Cached bulk commands must retain their longer deadlines.
edit(bridge,'const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD"||cmd.rfind("DYNPUT ",0)==0||cmd=="DYNREAD";',
    '''const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd=="NETREAD WORLD"||
        cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD"||cmd=="NETREAD ZONEREAD"||
        cmd.rfind("DYNPUT ",0)==0||cmd=="DYNREAD"||cmd=="NETREAD STORYREAD";''')
edit(bridge,'        while(!stop) {\n            std::string p;',
    '        while(!stop) {\n            const auto pose_pass=Clock::now();\n            std::string p;')
edit(bridge,'            if(Clock::now()>=next_world) {',
    '''            // A movement update always precedes bulk telemetry. Move active
            // travel requests ahead of bulk work. Never cache or replay them.
            if(net_negotiated&&!exchange_travel(s.fd)){report("ERROR travel");return;}
            const int bulk_choice=net_negotiated?cst_netopt::choose_bulk(Clock::now(),
                std::array<Clock::time_point,3>{next_world,next_zone,next_dynamic}):-1;
            if(Clock::now()>=next_world&&(!net_negotiated||bulk_choice==0)) {''')
# There are now two calls; change only the original, unconditional call.
edit(bridge,'            if(!exchange_travel(s.fd)){report("ERROR travel");return;}',
    '            if(!net_negotiated&&!exchange_travel(s.fd)){report("ERROR travel");return;}')
edit(bridge,'            if(Clock::now()>=next_zone){',
    '            if(Clock::now()>=next_zone&&(!net_negotiated||bulk_choice==1)){')
edit(bridge,'            if(Clock::now()>=next_dynamic){',
    '            if(Clock::now()>=next_dynamic&&(!net_negotiated||bulk_choice==2)){')
edit(bridge,'            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(35),[]{return stop.load();});',
    '''            const auto elapsed=duration_cast<milliseconds>(Clock::now()-pose_pass).count();
            const auto pause=net_negotiated?cst_netopt::sleep_ms(static_cast<unsigned>(std::clamp<int64_t>(elapsed,0,60000))):35u;
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(pause),[]{return stop.load();});''')
edit("src/bridge.h",'CST_API void cst_stop();','CST_API int cst_net_stats(char* output,unsigned capacity);\nCST_API void cst_stop();')
with bridge.open("a",encoding="utf-8") as f:
    f.write(r'''
int cst_net_stats(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        const auto stats=std::string("NET cache=")+(net_active.load()?"on":"off")+
            " pose_rtt_ms="+std::to_string(net_pose_rtt_us.load()/1000)+
            " tx="+std::to_string(net_sent.load())+" rx="+std::to_string(net_received.load())+
            " saved_rx="+std::to_string(net_saved.load())+" hits="+std::to_string(net_hits.load())+
            " rpc="+std::to_string(net_requests.load());
        return copy_world(stats,output,capacity);
    }catch(...){return -1;}
}
''')
# Opt in automatically from the official launcher; old standalone DLL
# consumers and historical protocol mocks retain the legacy exchange.
edit(worker,'setvar(L"CST_HUD",L"1");','setvar(L"CST_NET_OPT",L"1");setvar(L"CST_HUD",L"1");')
edit(hook,'    Status party_read=nullptr;',
    '''    Status net_stats=nullptr;
    void net_console(const char* args){
        const std::string cmd=args?args:"";
        if(!cmd.empty()&&cmd!="status"){Msg("[CST net] status");return;}
        char buf[512]{};
        if(!net_stats||net_stats(buf,sizeof(buf))<=0){Msg("[CST net] No network statistics");return;}
        Msg("[CST net] %s",buf);
        Msg("[CST net] pose_rtt includes server response time; tx/rx are completed application bytes, not VPN traffic.");
    }
    Status party_read=nullptr;''')
edit(hook,'party_read=nullptr;reset_party_view();',
    'net_stats=nullptr;party_read=nullptr;reset_party_view();')
edit(hook,'        party_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_party_read"));',
    '''        net_stats=reinterpret_cast<Status>(GetProcAddress(module,"cst_net_stats"));
        party_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_party_read"));''')
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
void cst_net_console(const char* args){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.net_console(args);
#endif
}
''')
con=root/"console_commands.cpp"
edit(con,'void cst_dynamic_console(const char* args);','''void cst_net_console(const char* args);
class CCC_CST_Net final : public IConsole_Command {
public:
    explicit CCC_CST_Net(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_net_console(args);}
};
void cst_dynamic_console(const char* args);''')
edit(con,'    CMD1(CCC_CST_Dynamic,"cst_dynamic");',
    '    CMD1(CCC_CST_Dynamic,"cst_dynamic");\n    CMD1(CCC_CST_Net,"cst_net");')

edit(hook,"[CST 0.21.0] frame hook active:","[CST 0.22.0] frame hook active:")
for path in ("CMakeLists.txt",server,worker,"src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.21.0","0.22.0")
for name in ("checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire","campaign_sync_wire","dynamic_world_wire"):
    edit(f"tests/{name}_test.py","0.21.0","0.22.0")
p=Path("ci/persistent_world_wire_test.py")
Path("tests/persistent_world_wire_test.py").write_text(p.read_text(encoding="utf-8").replace("0.21.0","0.22.0"),encoding="utf-8")
copyfile("ci/netopt_test.cpp","tests/netopt_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_netopt_test tests/netopt_test.cpp)\nadd_test(NAME network_optimization COMMAND cst_netopt_test)\n")
old=Path("ci-runtime/CST_0.21.0_README.txt")
new=old.with_name("CST_0.22.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.21.0 - Persistent World","0.22.0 - Network Optimization",1)+"""

Network optimization: official launcher enables CST_NET_OPT=1. Each
connection negotiates NETCAPS 1 and uses exact, connection-local
snapshot reuse for WORLD, ZONEREAD, STORYREAD, INTERREAD, PARTYREAD
and COOPREAD. Identical replies become NETSAME; fresh/changed data
remain full snapshots. The bridge reconstructs the exact response
before normal parsing and generation checks. Dynamic snapshots contain
age metadata and are intentionally not cached. Mutation commands,
travel, checkpoint transfer and player poses are never cached/replayed.
The oldest due of world/zone/dynamic bulk jobs is selected per pose pass;
active travel moves before bulk jobs. The loop targets a 50 ms interval
with a minimum 5 ms yield, rather than always adding a fixed 35 ms sleep.
Unnegotiated clients retain legacy scheduling and commands. This is
still a single TCP connection; large RPCs and actual network RTT can
delay player movement. No measured latency/FPS improvement is claimed.
cst_net status reports smoothed pose RPC time, completed application
payload bytes, unchanged-response hits and gross saved response bytes.
These are per connection, not measured network/VPN packet overhead.
Tests added; full Windows compilation and two-PC validation pending.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.21.0","0.22.0")+
    "\n0.22.0: согласованный кэш неизменных снимков, приоритет движения и совместных переходов, "
    "очередь тяжёлых обновлений и адаптивный интервал цикла. cst_net status. "
    "Реальные улучшения задержки ещё не измерены. Сборка вручную.\n",encoding="utf-8")
print("CST 0.22.0 Network Optimization overlay applied")
