#include "csce_give_client.hpp"
#include "net.hpp"
#include "csce_netopt.hpp"
#include "csce_npc_bulk.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "csce_checkpoint.hpp"
#include "csce_cutscene.hpp"
#include "csce_dialogue.hpp"
#include "bridge.h"
#include "remote_players.hpp"
#include "world_state.hpp"
#include "csce_session.hpp"
#include "csce_party.hpp"
#include "csce_lobby.hpp"
#include "csce_combat_view.hpp"
#include "csce_teamplay.hpp"
#include "csce_interactions.hpp"
#include "csce_dynamic_world.hpp"
#include "csce_environment_sync.hpp"
#include "csce_engine_opt.hpp"
#include "csce_story.hpp"
#include "csce_campaign_gate.hpp"
#include "csce_zone_census.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <mutex>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <condition_variable>
#include <algorithm>
#include <utility>
#include "csce_reload_guard.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <errno.h>
#endif
static_assert(sizeof(CstRemotePose)==80,"CST pose ABI mismatch");
static_assert(sizeof(CstRemotePlayer)==68,"CST ABI mismatch");
namespace {
using namespace std::chrono;
using Clock = steady_clock;
std::mutex lifecycle, data;
std::condition_variable wake;
std::atomic<bool> stop{true};
std::thread* worker=nullptr;
std::string pending, status="OFFLINE";
bool hide_pending=false;
// Persists beyond the HIDE acknowledgement. A bridge that has never
// published an actor may still be used by the legacy read-only tools.
bool awaiting_pose=false;
csce::Players players;
bool world_enabled=false, world_busy=false;
uint64_t world_generation=0;
std::string world_snapshot, world_result="OFF", world_pending;
unsigned current_self=0,current_host=0;
std::string coop_pending,coop_snapshot;
bool coop_enabled=false;
uint64_t coop_generation=0;
Clock::time_point coop_received{};
std::string delivery_request,delivery_reply,delivery_answered;
Clock::time_point delivery_reply_at{};
std::string inv_pending,inv_result,inv_scan,native_inv_scan;
// One explicit UI request per connection. Never blocks the game thread.
std::string give_pending,give_result;
uint64_t give_serial=0,give_active=0,give_gen=0;
unsigned give_self=0;
bool give_busy=false;
std::chrono::steady_clock::time_point give_at{},give_result_at{};

bool inv_busy=false;
uint64_t inv_generation=0;
std::string inter_pending,inter_snapshot;
bool inter_enabled=false;
uint64_t inter_generation=0;
Clock::time_point inter_received{};
std::string story_pending,story_snapshot,story_command,story_result;
bool story_busy=false,story_enabled=false;
uint64_t story_generation=0;
Clock::time_point story_received{};
uint64_t story_sample_serial=0;
std::string zone_pending,zone_snapshot;
bool zone_enabled=false;
uint64_t zone_generation=0;
Clock::time_point zone_received{};
void reset_zone(){zone_pending.clear();zone_snapshot.clear();zone_enabled=false;zone_received={};++zone_generation;}
std::string campaign_pending,campaign_snapshot,campaign_result;
bool campaign_enabled=false,campaign_busy=false;
Clock::time_point campaign_received{};
std::string lobby_pending,lobby_snapshot,lobby_result;
bool lobby_enabled=false,lobby_busy=false;
Clock::time_point lobby_received{};
std::string combat_recent;
Clock::time_point combat_requested{},combat_received{};
void reset_story(){
    combat_recent.clear();combat_requested={};combat_received={};
    lobby_pending.clear();lobby_snapshot.clear();lobby_result.clear();
    lobby_enabled=false;lobby_busy=false;lobby_received={};
    campaign_pending.clear();campaign_snapshot.clear();campaign_result.clear();
    campaign_enabled=false;campaign_busy=false;campaign_received={};reset_zone();
    if(story_busy||!story_command.empty())story_result="ERR interrupted_read_story_before_retry";
    story_pending.clear();story_snapshot.clear();story_command.clear();story_busy=false;story_enabled=false;story_received={};++story_generation;
}
std::string dynamic_pending,dynamic_snapshot;
csce_engine_opt::DynamicAge dynamic_age;
std::string dynamic_read_scratch;
bool dynamic_enabled=false;
uint64_t dynamic_generation=0;
Clock::time_point dynamic_received{};
void reset_dynamic(){
    dynamic_pending.clear();dynamic_snapshot.clear();dynamic_age={};std::string().swap(dynamic_read_scratch);dynamic_enabled=false;
    dynamic_received={};++dynamic_generation;
}
void reset_inter(){reset_dynamic();reset_story();inter_pending.clear();inter_snapshot.clear();inter_enabled=false;inter_received={};++inter_generation;}
void reset_inv() {
    reset_inter();
    if(inv_busy||!inv_pending.empty())inv_result="ERR interrupted_read_list_before_retry";
    delivery_request.clear();delivery_reply.clear();delivery_answered.clear();delivery_reply_at={};inv_pending.clear();inv_scan.clear();native_inv_scan.clear();inv_busy=false;
    give_pending.clear();give_result.clear();give_active=0;give_busy=false;++inv_generation;
}
bool party_enabled=false;
uint64_t party_generation=0;
std::string party_snapshot;
Clock::time_point party_received{};
std::string teamplay_pending,teamplay_snapshot,teamplay_result;
bool teamplay_enabled=false,teamplay_busy=false;
Clock::time_point teamplay_received{};
void reset_party(){
    party_enabled=false;party_snapshot.clear();party_received={};++party_generation;
    teamplay_enabled=false;teamplay_busy=false;teamplay_pending.clear();
    teamplay_snapshot.clear();teamplay_result.clear();teamplay_received={};
}
void reset_coop() {reset_party();reset_inv();coop_pending.clear();coop_snapshot.clear();coop_enabled=false;coop_received={};++coop_generation;}
void reset_world_cache(const char* reason) {
    world_snapshot.clear();
    world_pending.clear();
    world_busy=false;
    world_result=reason;
    ++world_generation;
}
void reset_travel();
void reset_world(const char* reason) {reset_travel();reset_world_cache(reason);current_self=current_host=0;reset_coop();}

double now_seconds() { return duration<double>(Clock::now().time_since_epoch()).count(); }
void report(std::string s) { std::lock_guard<std::mutex> l(data); if(s.rfind("ERROR",0)==0) {players.clear();reset_world("DISCONNECTED");} status=std::move(s); }
bool token(const std::string& s) {
    if(s.empty() || s.size()>48) return false;
    for(unsigned char c:s) if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')) return false;
    return true;
}
bool nonblock(Sock s) {
#ifdef _WIN32
    u_long mode=1; return ioctlsocket(s,FIONBIO,&mode)==0;
#else
    int f=fcntl(s,F_GETFL,0); return f>=0 && fcntl(s,F_SETFL,f|O_NONBLOCK)==0;
#endif
}
bool would_block() {
#ifdef _WIN32
    int e=WSAGetLastError(); return e==WSAEWOULDBLOCK || e==WSAEINPROGRESS || e==WSAEALREADY;
#else
    return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS || errno==EALREADY;
#endif
}
bool ready(Sock s, bool write, Clock::time_point deadline) {
#ifndef _WIN32
    if(s>=FD_SETSIZE) return false;
#endif
    while(!stop && Clock::now()<deadline) {
        fd_set set; FD_ZERO(&set); FD_SET(s,&set); timeval tv{0,50000};
#ifdef _WIN32
        int n=select(0,write?nullptr:&set,write?&set:nullptr,nullptr,&tv);
#else
        int n=select(s+1,write?nullptr:&set,write?&set:nullptr,nullptr,&tv);
#endif
        if(n>0) return true;
        if(n<0) return false;
    }
    return false;
}
bool dial(Sock s, sockaddr_in& addr) {
    if(!nonblock(s)) return false;
    if(connect(s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0) return true;
    if(!would_block() || !ready(s,true,Clock::now()+seconds(3))) return false;
    int err=0;
#ifdef _WIN32
    int len=sizeof(err);
#else
    socklen_t len=sizeof(err);
#endif
    return getsockopt(s,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&len)==0 && err==0;
}
bool exchange_raw(Sock s, const std::string& cmd, std::string& reply) {
    const bool bulk=cmd.rfind("WPACK ",0)==0||cmd=="WORLD"||cmd=="NETREAD WORLD"||
        cmd.rfind("ZONEPUT ",0)==0||cmd=="ZONEREAD"||cmd=="NETREAD ZONEREAD"||
        cmd.rfind("DYNPUT ",0)==0||cmd=="DYNREAD"||cmd=="NETREAD STORYREAD";
    auto deadline=Clock::now()+seconds(bulk?5:2); std::string out=cmd+'\n'; size_t pos=0;
    while(pos<out.size()) {
        if(!ready(s,true,deadline)) return false;
#ifdef _WIN32
        int n=send(s,out.data()+pos,static_cast<int>(out.size()-pos),0);
#else
        auto n=send(s,out.data()+pos,out.size()-pos,MSG_NOSIGNAL);
#endif
        if(n<0 && would_block()) continue;
        if(n<=0) return false;
        pos+=static_cast<size_t>(n);
    }
    reply.clear();
    while(reply.size()<csce::wire_capacity) {
        if(!ready(s,false,deadline)) return false;
        char chunk[4096];
        int n=recv(s,chunk,sizeof(chunk),0);
        if(n<0&&would_block())continue;
        if(n<=0)return false;
        for(int i=0;i<n;++i){
            const char c=chunk[i];
            if(c=='\n')return i==n-1;
            if(c!='\r'){
                if(reply.size()+1>=csce::wire_capacity)return false;
                reply+=c;
            }
        }
    }
    return false;
}

// Only the network worker owns this cache. Clear it on every new socket.
thread_local csce_netopt::Cache net_cache;
thread_local bool net_negotiated=false,net_delta=false;
std::atomic<bool> cst_handoff_used{false};
std::atomic<bool> net_active{false};
std::atomic<uint64_t> net_sent{0},net_received{0},net_saved{0},net_hits{0},
    net_requests{0},net_pose_rtt_us{0};
void net_reset(){
    net_cache.clear();net_negotiated=false;net_delta=false;net_active=false;
    net_sent=0;net_received=0;net_saved=0;net_hits=0;net_requests=0;net_pose_rtt_us=0;
}
bool exchange(Sock s,const std::string& command,std::string& reply){
    if(command.rfind("JOIN ",0)==0){
        const char* access=std::getenv("CST_ACCESS_TOKEN");
        if(access&&*access){
            std::string token(access);
            if(token.size()!=64||token.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
            std::string auth_reply;
            if(!exchange_raw(s,"AUTH "+command.substr(5)+" "+token,auth_reply)||auth_reply!="OK AUTH")return false;
        }
    }
    if(command.rfind("JOIN ",0)==0&&!cst_handoff_used.load()){
        const char* raw=std::getenv("CST_HANDOFF_TICKET");
        if(raw&&*raw){
            const std::string token(raw);
            if(token.size()!=64||token.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
            std::string accepted;
            if(!exchange_raw(s,"HANDOFF "+command.substr(5)+" "+token,accepted)||accepted!="OK HANDOFF")return false;
        }
    }
    const int index=net_negotiated?csce_netopt::index(command):-1;
    const auto wire=index<0?command:"NETREAD "+command;
    const auto started=Clock::now();
    if(!exchange_raw(s,wire,reply))return false;
    if(command.rfind("JOIN ",0)==0&&reply.rfind("OK JOIN ",0)==0)cst_handoff_used=true;
    net_sent.fetch_add(wire.size()+1,std::memory_order_relaxed);
    net_received.fetch_add(reply.size()+1,std::memory_order_relaxed);
    net_requests.fetch_add(1,std::memory_order_relaxed);
    if(command=="STATE2"||command=="STATE3"||command.rfind("POSEPROFILE ",0)==0||command.rfind("POSEACTOR ",0)==0||command.rfind("POSEACTOR2 ",0)==0||command=="STATE4"||command=="STATE5"||command=="STATE6"||command.rfind("POSEACTOR3 ",0)==0||command.rfind("POSEACTOR4 ",0)==0||
       command.rfind("POSESTATE ",0)==0||command.rfind("POSSTATE ",0)==0){
        const auto us=std::max<int64_t>(1,duration_cast<microseconds>(Clock::now()-started).count());
        net_pose_rtt_us.store(csce_netopt::update_rtt(net_pose_rtt_us.load(),uint64_t(us)));
    }
    if(index>=0){
        const bool same=reply=="NETSAME";
        const bool delta=reply.rfind("NETDELTA ",0)==0;
        const auto received=reply.size();
        if(!net_cache.decode(index,reply,net_delta))return false; // never invent a baseline
        if(same||delta){
            net_hits.fetch_add(1,std::memory_order_relaxed);
            if(reply.size()>received)net_saved.fetch_add(reply.size()-received,std::memory_order_relaxed);
        }
    }
    return true;
}
#include "csce_travel_bridge.inc"
#include "csce_checkpoint_bridge.inc"
#include "csce_cutscene_bridge.inc"
#include "csce_dialogue_bridge.inc"
void reset_travel(){travel.reset();checkpoint.reset();cst_scene.reset();cst_dialogue_box.reset();}
void session(std::string ip, unsigned port, std::string name) {
    net_reset();
    struct NetActiveScope { ~NetActiveScope(){net_active=false;} } active_scope;
    try {
        Net net; Socket s(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)); auto addr=endpoint(ip,port);
        if(s.fd==invalid || !dial(s.fd,addr)) { report("ERROR connect"); return; }
        low_latency(s.fd);
        std::string reply;
        if(!exchange(s.fd,"JOIN "+name,reply)) { report("ERROR join"); return; }
        if(reply.rfind("OK JOIN ",0)!=0) { report("ERROR "+reply); return; }
        std::istringstream joined(reply); std::string ok, join; unsigned self=0, host=0;
        if(!(joined>>ok>>join>>self>>host)||!self) { report("ERROR join ID"); return; }
        report(reply);
        const char* optimization=std::getenv("CST_NET_OPT");
        if(optimization&&std::string(optimization)=="1"){
            if(!exchange(s.fd,"NETCAPS2",reply)){report("ERROR network capabilities");return;}
            net_delta=reply=="NETCAPS 2";
            if(!net_delta&&!exchange(s.fd,"NETCAPS",reply)){report("ERROR network capabilities");return;}
            net_negotiated=net_delta||reply=="NETCAPS 1";net_active=net_negotiated;
        }
        CheckTransfer transfer;
        auto next_world=Clock::now(); auto next_coop=Clock::now()+milliseconds(80); auto next_inter=Clock::now()+milliseconds(240); auto next_story=Clock::now()+milliseconds(320); auto next_zone=Clock::now()+milliseconds(400);
        auto next_party=Clock::now()+milliseconds(300);
        auto next_dynamic=Clock::now()+milliseconds(650);
        csce_netopt::InventoryPacer inventory_pacer;
        uint64_t paced_inventory_generation=0;
        bool replica_stream=false,appearance_stream=false;
        while(!stop) {
            const auto pose_pass=Clock::now();
            std::string p;
            bool hide=false;
            uint64_t pose_generation=0;
            {
                std::lock_guard<std::mutex> l(data);
                hide=std::exchange(hide_pending,false);
                p=pending;
                pose_generation=world_generation;
            }
            // A new position from the same map must not overwrite an unload.
            if(hide&&(!exchange(s.fd,"HIDE",reply)||reply!="OK HIDE")) { report("ERROR hide"); return; }
            std::string motion=appearance_stream?"STATE6":replica_stream?"STATE4":"STATE2";
            if(p.rfind("POSEACTOR4 ",0)==0){appearance_stream=replica_stream=true;motion=p;}
            else if(p.rfind("POSEACTOR2 ",0)==0){appearance_stream=false;replica_stream=true;motion=p;}
            else if(p.rfind("POSEACTOR ",0)==0||p.rfind("POSEPROFILE ",0)==0){appearance_stream=replica_stream=false;motion=p;}
            else if(p.rfind("POSE ",0)==0)motion="POSESTATE"+p.substr(4);
            else if(p.rfind("POS ",0)==0)motion="POSSTATE"+p.substr(3);
            if(!exchange(s.fd,motion,reply)||reply.rfind("STATE ",0)!=0){report("ERROR state");return;}
            std::vector<csce::Pose> poses;
            if(!csce::parse(reply,poses,replica_stream,appearance_stream)) { report("ERROR invalid snapshot"); return; }
            {
              std::unique_lock<std::mutex> l(data);
              // A quickload can race an outstanding position request. Discard
              // the entire old reply, including host role, flags and status.
              if(hide_pending)continue;
              if(awaiting_pose&&p.empty()){
                  // Keep TCP alive, but do not poll or publish world data
                  // until we have acknowledged a new local actor.
                  wake.wait_for(l,milliseconds(50),[]{return stop.load()||hide_pending||!pending.empty();});
                  continue;
              }
              awaiting_pose=false;
              if(csce_reload::accept_pose(pose_generation,world_generation,hide_pending,!p.empty()))
                  players.update(poses,self,now_seconds());
              status=reply;
              std::istringstream h(reply);std::string label;h>>label>>host;
              if(current_host!=host) { reset_inv();reset_zone();reset_party();checkpoint.reset(); reset_story(); inter_snapshot.clear();inter_pending.clear();++inter_generation; coop_snapshot.clear();coop_pending.clear();++coop_generation; reset_world_cache(host?"HOST_CHANGED":"WAIT_HOST"); }
              current_self=self;current_host=host;
              if(self!=host&&!world_pending.empty()) {world_pending.clear();world_result="ERR host_only";}
            }
            // A movement update always precedes bulk telemetry. Move active
            // travel requests ahead of bulk work. Never cache or replay them.
            if(net_negotiated&&!exchange_travel(s.fd)){report("ERROR travel");return;}
            const int bulk_choice=net_negotiated?csce_netopt::choose_npc_bulk(Clock::now(),
                std::array<Clock::time_point,3>{next_world,next_zone,next_dynamic}):-1;
            if(Clock::now()>=next_world&&(!net_negotiated||bulk_choice==0)) {
                next_world=Clock::now()+milliseconds(500);
                std::string batch;
                bool enabled=false;
                uint64_t generation=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    enabled=world_enabled&&!hide_pending;
                    generation=world_generation;
                    if(enabled){batch.swap(world_pending);world_busy=!batch.empty();}
                }
                if(enabled) {
                    if(!batch.empty()) {
                        // One round trip per complete snapshot, rather than one per entity.
                        if(!batch.empty() && batch.back()=='\n') batch.pop_back();
                        std::replace(batch.begin(),batch.end(),'\n','|');
                        if(!exchange(s.fd,"WPACK "+batch,reply)) {report("ERROR world write");return;}
                        bool accepted=reply=="OK WPACK";
                        {std::lock_guard<std::mutex> l(data);if(generation==world_generation){world_busy=false;world_result=accepted?"COMMITTED":"ERR rejected";}}
                    }
                    if(!exchange(s.fd,"WORLD",reply)) {report("ERROR world read");return;}
                    {std::lock_guard<std::mutex> l(data);if(world_enabled&&generation==world_generation) {if(reply.rfind("WORLD ",0)==0) {
                        std::istringstream h(reply); std::string label; uint64_t revision=0; unsigned owner=0;
                        if((h>>label>>revision>>owner) && (!owner || owner==current_host)) world_snapshot=reply;
                        else {world_snapshot.clear();world_result="WAIT_HOST_STATE";}
                    } else {world_snapshot.clear();world_result="ERR unsupported_world";}}}
                }
            }
            if(Clock::now()>=next_coop) {
                next_coop=Clock::now()+milliseconds(500);
                std::string update; bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);enabled=coop_enabled;generation=coop_generation;update.swap(coop_pending);}
                if(enabled) {
                    if(!exchange(s.fd,update.empty()?"COOPREAD":update,reply)) {report("ERROR coop read");return;}
                    csce_sync::Snapshot snapshot;
                    const bool valid=csce_sync::parse_snapshot(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(coop_enabled&&generation==coop_generation) {
                        if(valid&&snapshot.host==current_host){coop_snapshot=reply;coop_received=Clock::now();}
                        else {coop_snapshot.clear();coop_received={};}
                    }
                }
            }
            std::string inv_cmd,ground_scan,personal_scan;uint64_t inventory_generation=0;
            {std::lock_guard<std::mutex> l(data);
                inventory_generation=inv_generation;
                inv_cmd.swap(inv_pending);ground_scan.swap(inv_scan);personal_scan.swap(native_inv_scan);
                if(!inv_cmd.empty())inv_busy=true;
            }
            if(!inv_cmd.empty()){
                if(!exchange(s.fd,inv_cmd,reply)){report("ERROR inventory exchange");return;}
                std::lock_guard<std::mutex> l(data);
                if(inv_generation==inventory_generation){inv_result=reply;inv_busy=false;}
            }
            {
                std::lock_guard<std::mutex> l(data);
                if(paced_inventory_generation!=inv_generation){
                    inventory_pacer.clear();paced_inventory_generation=inv_generation;
                }
                if(inventory_generation!=inv_generation)personal_scan.clear();
            }
            if(!personal_scan.empty()&&(!net_negotiated||
                    inventory_pacer.due(personal_scan,Clock::now()))){
                if(!exchange(s.fd,personal_scan,reply)){report("ERROR native inventory exchange");return;}
                inventory_pacer.acknowledge(personal_scan,reply,Clock::now());
            }
            {
                std::string command;
                uint64_t serial=0,generation=0;
                unsigned requester=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    if(give_busy&&(give_gen!=inv_generation||give_self!=current_self||hide_pending)){
                        give_pending.clear();give_result.clear();give_busy=false;give_active=0;
                    }
                    if(give_busy&&!give_pending.empty()){
                        serial=give_active;generation=give_gen;requester=give_self;
                        if(Clock::now()-give_at>std::chrono::seconds(3)){
                            give_result="ERR native_give_queue_expired";give_result_at=Clock::now();
                            give_pending.clear();give_busy=false;
                        }else command.swap(give_pending);
                    }
                }
                if(!command.empty()){
                    if(command.rfind("NATIVEGIVESELECT ",0)==0||command.rfind("NATIVEGIVESELECT2 ",0)==0||command.rfind("NATIVEGIVESELECT3 ",0)==0)command+=" "+std::to_string(serial);
                    std::string result;
                    if(!exchange(s.fd,command,result)){report("ERROR native give exchange");return;}
                    std::lock_guard<std::mutex> l(data);
                    if(give_active==serial&&give_gen==generation&&generation==inv_generation&&
                       requester==current_self&&!hide_pending){
                        give_result=result.size()<=4096?std::move(result):"ERR native_give_response";
                        give_result_at=Clock::now();give_busy=false;
                    }
                }
            }
            {
                std::string work;
                {std::lock_guard<std::mutex> l(data);if(inv_generation==inventory_generation)work.swap(delivery_request);}
                if(!work.empty()){
                    std::string response;
                    if(!exchange(s.fd,work,response)){report("ERROR native delivery exchange");return;}
                    std::lock_guard<std::mutex> l(data);
                    if(inv_generation==inventory_generation&&!hide_pending&&response.size()<=512){
                        delivery_reply=response=="OK NATIVEGIVERECEIPT"?"ACK "+work:std::move(response);
                        delivery_answered=work;
                        delivery_reply_at=Clock::now();
                    }
                }
            }
            if(!ground_scan.empty()&&self==host){
                if(!exchange(s.fd,ground_scan,reply)){report("ERROR inventory scan");return;}
            }
            if(Clock::now()>=next_inter){
                next_inter=Clock::now()+milliseconds(500);
                std::string scan;bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);enabled=inter_enabled;generation=inter_generation;scan.swap(inter_pending);}
                if(enabled){
                    if(!scan.empty()&&self==host&&!exchange(s.fd,scan,reply)){report("ERROR interactions upload");return;}
                    if(!exchange(s.fd,"INTERREAD",reply)){report("ERROR interactions read");return;}
                    csce_inter::Snapshot snapshot;const bool valid=csce_inter::parse(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(inter_enabled&&generation==inter_generation){
                        if(valid&&(!snapshot.host||snapshot.host==current_host)){inter_snapshot=reply;inter_received=Clock::now();}
                        else {inter_snapshot.clear();inter_received={};}
                    }
                }
            }
            if(Clock::now()>=next_story){
                next_story=Clock::now()+milliseconds(500);
                std::string scan,cmd;bool enabled=false;uint64_t gen=0;
                {std::lock_guard<std::mutex> l(data);
                    enabled=story_enabled;gen=story_generation;scan.swap(story_pending);cmd.swap(story_command);
                    if(!cmd.empty())story_busy=true;
                }
                bool combat_poll=false;
                {
                    std::lock_guard<std::mutex> l(data);
                    combat_poll=gen==story_generation&&current_self&&!hide_pending&&
                        combat_requested!=Clock::time_point{}&&Clock::now()-combat_requested<milliseconds(1500);
                }
                if(combat_poll){
                    if(!exchange(s.fd,"COMBATRECENT",reply)){report("ERROR combat view");return;}
                    csce_combat_view::View v;
                    const bool valid=csce_combat_view::decode(reply,v);
                    std::lock_guard<std::mutex> l(data);
                    if(gen==story_generation&&!hide_pending&&current_self){
                        if(valid&&v.owner==current_host){combat_recent=reply;combat_received=Clock::now();}
                        else{combat_recent.clear();combat_received={};}
                    }
                }
                if(enabled){
                    if(!scan.empty()&&!exchange(s.fd,scan,reply)){report("ERROR story upload");return;}
                    if(!cmd.empty()){
                        if(!exchange(s.fd,cmd,reply)){report("ERROR story readiness");return;}
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation){story_result=reply;story_busy=false;}
                    }
                    std::string mode_command;bool campaign_poll=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        campaign_poll=campaign_enabled&&gen==story_generation&&!hide_pending;
                        if(campaign_poll){mode_command.swap(campaign_pending);campaign_busy=!mode_command.empty();}
                    }
                    if(campaign_poll){
                        if(!mode_command.empty()){
                            if(!exchange(s.fd,mode_command,reply)){report("ERROR campaign mode");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(gen==story_generation){campaign_result=reply;campaign_busy=false;}
                        }
                        if(!exchange(s.fd,"CAMPAIGNREAD",reply)){report("ERROR campaign read");return;}
                        csce_campaign_gate::Report r;const bool ok=csce_campaign_gate::parse(reply,r);
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation&&campaign_enabled&&!hide_pending){
                            if(ok&&r.host==current_host&&r.rows.count(current_self)){
                                campaign_snapshot=reply;campaign_received=Clock::now();
                            }else{campaign_snapshot.clear();campaign_received={};}
                        }
                    }
                    std::string lobby_cmd;bool lobby_poll=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        lobby_poll=lobby_enabled&&gen==story_generation&&!hide_pending;
                        if(lobby_poll){lobby_cmd.swap(lobby_pending);lobby_busy=!lobby_cmd.empty();}
                    }
                    if(lobby_poll){
                        if(!lobby_cmd.empty()){
                            if(!exchange(s.fd,lobby_cmd,reply)){report("ERROR lobby action");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(gen==story_generation){
                                csce_lobby::View result;
                                lobby_result=csce_lobby::decode(reply,result)?"OK lobby action":reply.substr(0,120);
                                lobby_busy=false;
                            }
                        }
                        if(!exchange(s.fd,"LOBBYREAD",reply)){report("ERROR lobby read");return;}
                        csce_lobby::View view;const bool valid=csce_lobby::decode(reply,view);
                        std::lock_guard<std::mutex> l(data);
                        if(gen==story_generation&&lobby_enabled&&!hide_pending){
                            if(valid&&view.self==current_self&&view.host==current_host){
                                lobby_snapshot=reply;lobby_received=Clock::now();
                            }else{lobby_snapshot.clear();lobby_received={};}
                        }
                    }
                    if(!exchange(s.fd,"STORYREAD2",reply)){report("ERROR story read");return;}
                    if(reply.rfind("ERR",0)==0&&!exchange(s.fd,"STORYREAD",reply)){report("ERROR story legacy read");return;}
                    csce_story::Snapshot story;const bool valid=csce_story::parse(reply,story);
                    std::lock_guard<std::mutex> l(data);
                    if(story_enabled&&gen==story_generation){
                        if(valid&&story.host==current_host){story_snapshot=reply;story_received=Clock::now();++story_sample_serial;}
                        else {story_snapshot.clear();story_received={};}
                    }
                }
            }
            try {
                if(!transfer.advance(s.fd)){report("ERROR checkpoint transfer");return;}
                if(!cst_scene_exchange(s.fd)){report("ERROR cutscene state");return;}
                if(!cst_dialogue_exchange(s.fd)){report("ERROR dialogue state");return;}
            } catch(const std::exception&) {transfer.finish("ERR file_access");}
            if(!net_negotiated&&!exchange_travel(s.fd)){report("ERROR travel");return;}
            if(Clock::now()>=next_zone&&(!net_negotiated||bulk_choice==1)){
                next_zone=Clock::now()+milliseconds(1000);
                std::string scan;bool enabled=false;uint64_t gen=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    enabled=zone_enabled&&!hide_pending;
                    gen=zone_generation;
                    if(enabled)scan.swap(zone_pending);
                }
                if(enabled){
                    if(!scan.empty()&&self==host&&!exchange(s.fd,scan,reply)){report("ERROR zone upload");return;}
                    if(!exchange(s.fd,"ZONEREAD",reply)){report("ERROR zone read");return;}
                    csce_zone::Snapshot snap;const bool valid=csce_zone::parse(reply,snap);
                    std::lock_guard<std::mutex> l(data);
                    if(zone_enabled&&gen==zone_generation){
                        if(valid&&(!snap.owner||snap.owner==current_host)){zone_snapshot=reply;zone_received=Clock::now();}
                        else {zone_snapshot.clear();zone_received={};}
                    }
                }
            }
            if(Clock::now()>=next_party){
                next_party=Clock::now()+milliseconds(1000);
                bool enabled=false;uint64_t generation=0;
                {std::lock_guard<std::mutex> l(data);
                    enabled=party_enabled&&!hide_pending;generation=party_generation;
                }
                if(enabled){
                    std::string signal;bool poll_team=false;
                    {
                        std::lock_guard<std::mutex> l(data);
                        poll_team=teamplay_enabled&&generation==party_generation&&!hide_pending;
                        if(poll_team){signal.swap(teamplay_pending);teamplay_busy=!signal.empty();}
                    }
                    if(poll_team){
                        if(!signal.empty()){
                            if(!exchange(s.fd,signal,reply)){report("ERROR team signal");return;}
                            std::lock_guard<std::mutex> l(data);
                            if(generation==party_generation){teamplay_result=reply;teamplay_busy=false;}
                        }
                        if(!exchange(s.fd,"TEAMPLAYREAD",reply)){report("ERROR team play");return;}
                        csce_teamplay::Report team;const bool ok=csce_teamplay::parse(reply,team);
                        std::lock_guard<std::mutex> l(data);
                        if(generation==party_generation&&teamplay_enabled&&!hide_pending){
                            if(ok&&team.self==current_self&&team.host==current_host){
                                teamplay_snapshot=reply;teamplay_received=Clock::now();
                            }else{teamplay_snapshot.clear();teamplay_received={};}
                        }
                    }
                    if(!exchange(s.fd,"PARTYREAD",reply)){report("ERROR party read");return;}
                    csce_party::Snapshot snapshot;
                    const bool valid=csce_party::parse(reply,snapshot);
                    std::lock_guard<std::mutex> l(data);
                    if(party_enabled&&generation==party_generation&&!hide_pending){
                        if(valid&&snapshot.self==current_self&&snapshot.host==current_host){
                            party_snapshot=reply;party_received=Clock::now();
                        }else {party_snapshot.clear();party_received={};}
                    }
                }
            }
            if(Clock::now()>=next_dynamic&&(!net_negotiated||bulk_choice==2)){
                next_dynamic=Clock::now()+milliseconds(1000);
                std::string scan;bool enabled=false;uint64_t generation=0;
                {
                    std::lock_guard<std::mutex> l(data);
                    enabled=dynamic_enabled&&!hide_pending;generation=dynamic_generation;
                    if(enabled)scan.swap(dynamic_pending);
                }
                if(enabled){
                    if(!scan.empty()&&self==host){
                        if(!exchange(s.fd,scan,reply)){report("ERROR dynamic upload");return;}
                        if(reply!="OK DYNPUT"){
                            std::lock_guard<std::mutex> l(data);
                            if(generation==dynamic_generation){dynamic_snapshot.clear();dynamic_age={};dynamic_received={};}
                        }
                    }
                    if(!exchange(s.fd,"DYNREAD",reply)){report("ERROR dynamic read");return;}
                    csce_dynamic::Snapshot v;const bool valid=csce_dynamic::parse(reply,v);
                    std::lock_guard<std::mutex> l(data);
                    if(dynamic_enabled&&generation==dynamic_generation&&!hide_pending){
                        if(valid&&(!v.host||v.host==current_host)&&dynamic_age.set(reply,v.host,v.age_ms)){
                            dynamic_snapshot=reply;dynamic_received=Clock::now();
                        }else {dynamic_snapshot.clear();dynamic_age={};dynamic_received={};}
                    }
                }
            }
            const auto elapsed=duration_cast<milliseconds>(Clock::now()-pose_pass).count();
            const auto pause=net_negotiated?csce_netopt::sleep_ms(static_cast<unsigned>(std::clamp<int64_t>(elapsed,0,60000))):35u;
            std::unique_lock<std::mutex> l(data); wake.wait_for(l,milliseconds(pause),[]{return stop.load()||hide_pending;});
        }
    } catch(...) { report("ERROR network"); }
}
void run(std::string ip,unsigned port,std::string name) {
    unsigned delay=250;
    while(!stop) {
        report("CONNECTING"); auto started=Clock::now(); session(ip,port,name);
        if(stop) break;
        if(Clock::now()-started>seconds(5)) delay=250;
        report("RECONNECTING");
        std::unique_lock<std::mutex> l(data); players.clear();
        wake.wait_for(l,milliseconds(delay),[]{return stop.load();});
        delay=std::min(4000u,delay*2);
    }
}
void stop_locked() {
    stop=true; wake.notify_all(); if(worker) { if(worker->joinable()) worker->join(); delete worker; worker=nullptr; }
    std::lock_guard<std::mutex> l(data); pending.clear(); hide_pending=false; awaiting_pose=false; players.clear(); status="OFFLINE"; world_enabled=false;reset_world("OFF");
}
// Explicit cst_stop is required before DLL unload. Never join in DllMain.
}
int cst_start(const char* ip,unsigned port,const char* name) {
    try {
        if(!ip||!name||!port||port>65535||!token(name)) return 0;
        std::lock_guard<std::mutex> l(lifecycle); stop_locked(); stop=false; report("CONNECTING");
        try { worker=new std::thread(run,std::string(ip),port,std::string(name)); }
        catch(...) { stop=true; report("ERROR thread"); return 0; }
        return 1;
    } catch(...) { return 0; }
}
int cst_tick(const char* level,float x,float y,float z) {
    try {
        if(stop||!level||!token(level)||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>100000||std::abs(y)>100000||std::abs(z)>100000) return 0;
        std::ostringstream s; s.imbue(std::locale::classic()); s<<std::setprecision(9)<<"POS "<<level<<' '<<x<<' '<<y<<' '<<z;
        std::lock_guard<std::mutex> l(data); pending=s.str(); return 1;
    } catch(...) { return 0; }
}
int cst_status(char* output,unsigned capacity) {
    try { if(!output||!capacity) return 0; std::lock_guard<std::mutex> l(data); auto n=std::min<size_t>(capacity-1,status.size()); std::memcpy(output,status.data(),n); output[n]=0; return static_cast<int>(n); } catch(...) { return 0; }
}
void cst_stop() { std::lock_guard<std::mutex> l(lifecycle); stop_locked(); }

int cst_remote_players(const char* level,CstRemotePlayer* output,unsigned capacity) {
    try {
        if(!level||!token(level)||(!output&&capacity)) return -1;
        std::lock_guard<std::mutex> l(data); auto visible=players.visible(level,now_seconds());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i) { const auto& p=visible[i]; output[i]={}; output[i].id=p.id; output[i].x=p.x; output[i].y=p.y; output[i].z=p.z; std::memcpy(output[i].name,p.name.c_str(),p.name.size()+1); }
        return static_cast<int>(n);
    } catch(...) { return -1; }
}

int cst_pose(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit) {
    try {
        if(stop||!level||!token(level)||!csce::coord(x)||!csce::coord(y)||!csce::coord(z)||!csce::valid_pose(yaw,motion,outfit)) return 0;
        std::ostringstream s; s.imbue(std::locale::classic()); s<<std::setprecision(9)<<"POSE "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '<<motion<<' '<<outfit;
        std::lock_guard<std::mutex> l(data); if(stop) return 0; pending=s.str(); return 1;
    } catch(...) {return 0;}
}
int cst_clear_pose() {
    try {
        std::lock_guard<std::mutex> l(data);
        if(stop)return 0;
        pending.clear();
        hide_pending=true;
        awaiting_pose=true;
        status="LOADING";
        players.clear();
        reset_world(world_enabled?"READY":"OFF");
        wake.notify_all();
        return 1;
    }catch(...){return 0;}
}
int cst_remote_poses(const char* level,CstRemotePose* output,unsigned capacity) {
    try {
        if(!level||!token(level)||(!output&&capacity)) return -1;
        std::lock_guard<std::mutex> l(data); auto visible=players.visible(level,now_seconds());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i) {const auto& p=visible[i]; output[i]={}; auto& o=output[i]; o.id=p.id; o.x=p.x; o.y=p.y; o.z=p.z; o.yaw=p.yaw; o.motion=p.motion; o.outfit=p.outfit; std::memcpy(o.name,p.name.c_str(),p.name.size()+1);}
        return static_cast<int>(n);
    } catch(...) {return -1;}
}

int cst_world_enable(int enabled) {
    try {std::lock_guard<std::mutex> l(data);if(stop) return 0;world_enabled=enabled!=0;if(!world_enabled){reset_world_cache("OFF");}else world_result="READY";return 1;}catch(...){return 0;}
}
int cst_world_submit(const char* input) {
    try {
        if(!input||stop) return 0;
        std::string batch(input);if(batch.empty()||batch.size()>=csce::world_capacity-8) return 0;
        std::istringstream lines(batch);std::string line,op;unsigned count=0;
        csce::WorldState check;
        while(std::getline(lines,line)) {
            if(line.empty()||line.size()>480||++count>csce::entity_limit+19) return 0;
            std::istringstream in(line);in.imbue(std::locale::classic());in>>op;
            if(count==1&&op!="WBEGIN") return 0;
            if(count>1&&op=="WBEGIN") return 0;
            if(op!="WBEGIN"&&op!="WMETA"&&op!="WENTITY"&&op!="WSQUAD"&&op!="WFACTION"&&op!="WCOMMIT") return 0;
            if(check.command(1,1,op,in).rfind("OK ",0)!=0) return 0;
            if(op=="WCOMMIT"&&lines.peek()!=EOF) return 0;
        }
        if(op!="WCOMMIT"||check.active) return 0;
        std::lock_guard<std::mutex> l(data);
        if(!world_enabled||!current_self||current_self!=current_host||world_busy||!world_pending.empty()) return 0;
        world_pending=std::move(batch);world_result="QUEUED";return 1;
    }catch(...){return 0;}
}
static int copy_world(const std::string& value,char* output,unsigned capacity) {
    if(!output||capacity<=value.size()) return -1;
    std::memcpy(output,value.c_str(),value.size()+1);return static_cast<int>(value.size());
}
int cst_world_read(char* output,unsigned capacity) {try {std::lock_guard<std::mutex> l(data);return copy_world(world_snapshot,output,capacity);}catch(...){return -1;}}
int cst_world_status(char* output,unsigned capacity) {try {std::lock_guard<std::mutex> l(data);return copy_world(world_result,output,capacity);}catch(...){return -1;}}

int cst_world_role() {try {std::lock_guard<std::mutex> l(data);return !current_self?0:(current_self==current_host?2:1);}catch(...){return 0;}}

int cst_sync_submit(const char* input) {
    try {
        if(!input||stop)return 0;
        std::string update(input);csce_sync::Player p;csce_sync::Environment e;bool has=false;
        if(!csce_sync::parse_update(update,p,e,has))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||(has&&current_self!=current_host))return 0;
        coop_pending=std::move(update);coop_enabled=true;return 1;
    } catch(...) {return 0;}
}
int cst_sync_read(char* output,unsigned capacity) {
    try {
        std::lock_guard<std::mutex> l(data);
        if(!output||!capacity)return -1;
        const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-coop_received).count();
        if(coop_snapshot.empty()||elapsed<0||elapsed>4000){output[0]=0;return 0;}
        const auto aged=csce_environment::aged_coop(coop_snapshot,static_cast<unsigned>(elapsed));
        if(aged.empty()){output[0]=0;return 0;}
        return copy_world(aged,output,capacity);
    }catch(...){return -1;}
}

int cst_inventory_request(const char* command){
    try{
        if(!command||stop)return 0;std::string s(command);
        if(s.size()>256||s.find_first_of("\r\n|")!=std::string::npos||
            (s!="INVREAD"&&s!="INVGROUND"&&s.rfind("INVDO ",0)!=0&&
             s!="NINVREAD"&&s.rfind("NINVPUT ",0)!=0&&s.rfind("NINVTAKE ",0)!=0&&
             s.rfind("NINVACK ",0)!=0&&s.rfind("NINVFAIL ",0)!=0))return 0;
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
        if(s.size()>8192||(s.rfind("INVSCAN ",0)!=0&&s.rfind("NATIVEINVPUT ",0)!=0)||s.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self)return 0;
        if(s.rfind("NATIVEINVPUT ",0)==0){native_inv_scan=std::move(s);return 1;}
        if(current_self!=current_host)return 0;
        inv_scan=std::move(s);return 1;
    }catch(...){return 0;}
}

int cst_interact_enable(){
    try{std::lock_guard<std::mutex> l(data);if(stop||!current_self)return 0;inter_enabled=true;return 1;}catch(...){return 0;}
}
int cst_interact_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input);
        if(s.size()>16384||s.rfind("INTERSCAN ",0)!=0||s.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host)return 0;
        inter_enabled=true;inter_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_interact_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(inter_snapshot.empty()||Clock::now()-inter_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(inter_snapshot,output,capacity);
    }catch(...){return -1;}
}

int cst_story_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;csce_story::Journal j;
        if(s.size()>65536||s.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op)||op!="STORYSCAN"||!csce_story::read(in,j)||!csce_story::end(in))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self)return 0;
        story_enabled=true;story_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_story_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(story_snapshot.empty()||Clock::now()-story_received>seconds(4)){output[0]=0;return 0;}
        return copy_world(story_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_story_mark(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;uint64_t rev;unsigned ready;
        if(s.size()>64||s.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op))return 0;
        if(op=="CAMPAIGNANCHOR"||op=="SHAREDSAVE"){
            uint64_t checkpoint_rev=0;
            if(!(in>>rev>>checkpoint_rev)||!rev||!checkpoint_rev||!csce_story::end(in))return 0;
        }else if(op=="CHARSAVE"){
            std::string revision;
            if(!(in>>revision)||revision.empty()||revision.size()>20||
               revision.find_first_not_of("0123456789")!=std::string::npos||!csce_story::end(in))return 0;
        }else if(op=="CAMPAIGNACK"){
            std::string epoch,revision;
            if(!(in>>epoch>>revision)||epoch.empty()||revision.empty()||epoch.size()>20||revision.size()>20||
               epoch.find_first_not_of("0123456789")!=std::string::npos||
               revision.find_first_not_of("0123456789")!=std::string::npos||!csce_story::end(in))return 0;
        }else if(op=="CHARSTATUS"||op=="CAMPAIGNSYNC"||op=="CAMPAIGNRECOVERY"||op=="SHAREDSAVESTATUS"||op=="SHAREDPLAYER"||op=="SHAREDSAVEHISTORY"){
            if(!csce_story::end(in))return 0;
        }else if(!(in>>rev>>ready)||(op!="STORYREADY"&&op!="STORYFULLREADY")||ready>1||!csce_story::end(in))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!story_enabled||story_busy||!story_command.empty()||!story_result.empty())return 0;
        story_command=s;return 1;
    }catch(...){return 0;}
}
int cst_story_status(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(story_result.empty()){output[0]=0;return 0;}
        auto n=copy_world(story_result,output,capacity);if(n>=0)story_result.clear();return n;
    }catch(...){return -1;}
}

int cst_zone_enable(){
    try{std::lock_guard<std::mutex> l(data);if(stop||!current_self)return 0;zone_enabled=true;return 1;}catch(...){return 0;}
}
int cst_zone_submit(const char* input){
    try{
        if(!input||stop)return 0;std::string s(input),op;csce_zone::Census census;
        if(s.size()>=csce_zone::capacity-128||s.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::istringstream in(s);
        if(!(in>>op)||op!="ZONEPUT"||!csce_zone::read(in,census))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host)return 0;
        zone_enabled=true;zone_pending=std::move(s);return 1;
    }catch(...){return 0;}
}
int cst_zone_read(char* output,unsigned capacity){
    try{std::lock_guard<std::mutex> l(data);if(!output||!capacity)return -1;
        if(zone_snapshot.empty()||Clock::now()-zone_received>seconds(5)){output[0]=0;return 0;}
        return copy_world(zone_snapshot,output,capacity);
    }catch(...){return -1;}
}

#include "csce_travel_api.inc"
#include "csce_checkpoint_api.inc"
#include "csce_cutscene_api.inc"
#include "csce_dialogue_api.inc"

int cst_pose_profile(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,const char* faction,unsigned alive){
    try{
        if(stop||!level||!token(level)||!faction||!csce::token(faction)||alive>1||!csce::coord(x)||!csce::coord(y)||!csce::coord(z)||!csce::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEPROFILE "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '<<motion<<' '<<outfit<<' '<<faction<<' '<<alive;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}
int cst_remote_presence(const char* level,CstPresence* output,unsigned capacity){
    static_assert(sizeof(CstPresence)==132,"CST presence ABI mismatch");
    try{
        if(!level||!token(level)||(!output&&capacity))return -1;
        std::lock_guard<std::mutex> l(data);auto visible=players.visible(level,now_seconds());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i){
            const auto& p=visible[i];auto& o=output[i];o={};
            o.id=p.id;o.x=p.x;o.y=p.y;o.z=p.z;o.yaw=p.yaw;o.motion=p.motion;o.outfit=p.outfit;o.alive=p.alive;
            std::memcpy(o.name,p.name.c_str(),p.name.size()+1);
            std::memcpy(o.faction,p.faction.c_str(),p.faction.size()+1);
        }
        return static_cast<int>(n);
    }catch(...){return -1;}
}

int cst_party_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        std::lock_guard<std::mutex> l(data);
        output[0]=0;
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;
        if(party_snapshot.empty()||Clock::now()-party_received>seconds(3))return 0;
        return copy_world(party_snapshot,output,capacity);
    }catch(...){return -1;}
}

int cst_dynamic_enable(){
    try{
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        dynamic_enabled=true;return 1;
    }catch(...){return 0;}
}
int cst_dynamic_submit(const char* input){
    try{
        if(!input||stop)return 0;
        std::string text(input),op;
        if(text.size()>=csce_dynamic::capacity||text.find_first_of("\r\n|")!=std::string::npos)return 0;
        std::istringstream in(text);in.imbue(std::locale::classic());
        csce_dynamic::World w;
        if(!(in>>op)||op!="DYNPUT"||!csce_dynamic::read(in,w)||!csce_dynamic::end(in)||w.map=="-")return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||current_self!=current_host||hide_pending)return 0;
        dynamic_enabled=true;dynamic_pending=std::move(text);return 1;
    }catch(...){return 0;}
}
int cst_dynamic_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        std::lock_guard<std::mutex> l(data);
        if(stop||hide_pending||dynamic_snapshot.empty()||
           Clock::now()-dynamic_received>milliseconds(1500)){output[0]=0;return 0;}
        // Account for time spent cached in the bridge, not just age at
        // server serialization, before allowing a native visual FX start.
        const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-dynamic_received).count();
        if(!dynamic_age.fresh(dynamic_snapshot,elapsed,dynamic_read_scratch)){output[0]=0;return 0;}
        return copy_world(dynamic_read_scratch,output,capacity);
    }catch(...){return -1;}
}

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

// Called under data mutex only. Revalidate session identity and freshness
// in the same critical section as queueing a UI action.
static bool cst_ui_session_locked(unsigned long long epoch,bool require_map){
    if(stop||!current_self||(require_map&&!current_host)||hide_pending||epoch!=party_generation||
       party_snapshot.empty()||Clock::now()-party_received>seconds(3))return false;
    csce_party::Snapshot roster;
    if(!csce_party::parse(party_snapshot,roster)||roster.self!=current_self||
       roster.host!=current_host)return false;
    if(!require_map)return true;
    for(const auto& m:roster.members)
        if(m.id==current_self)return m.map!="-";
    return false;
}
int cst_ui_roster(char* output,unsigned capacity,unsigned long long* epoch){
    try{
        if(!output||!capacity||!epoch)return -1;
        output[0]=0;*epoch=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;
        if(!cst_ui_session_locked(party_generation,false))return 0;
        const int n=copy_world(party_snapshot,output,capacity);
        if(n>0)*epoch=party_generation;
        return n;
    }catch(...){return -1;}
}
int cst_ui_fetch(unsigned long long epoch,const char* path){
    try{
        if(!path||!*path)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||checkpoint.pending)return 0;
        // Construct the potentially throwing path before mutating the queue.
        std::filesystem::path target(path);
        checkpoint.reset();checkpoint.path=std::move(target);
        checkpoint.upload=false;checkpoint.result="QUEUED";checkpoint.pending=true;
        return 1;
    }catch(...){return 0;}
}
int cst_ui_ready(unsigned long long epoch,int ready){
    try{
        if(ready!=0&&ready!=1)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!story_enabled||story_busy||
           !story_command.empty()||!story_result.empty()||story_snapshot.empty()||
           Clock::now()-story_received>seconds(4))return 0;
        csce_story::Snapshot story;
        if(!csce_story::parse(story_snapshot,story)||story.host!=current_host||
           !story.members.count(current_self))return 0;
        story_command="STORYFULLREADY "+std::to_string(story.revision)+(ready?" 1":" 0");
        return 1;
    }catch(...){return 0;}
}

// UI mutations are queued under the existing bridge data mutex.
int cst_campaign_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        campaign_enabled=true;
        if(campaign_snapshot.empty()||Clock::now()-campaign_received>seconds(3))return 0;
        return copy_world(campaign_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_campaign_mode(unsigned long long epoch,int desired){
    try{
        if(desired!=0&&desired!=1)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||current_self!=current_host||
           !story_enabled||!campaign_enabled||campaign_busy||!campaign_pending.empty()||
           campaign_snapshot.empty()||Clock::now()-campaign_received>seconds(3))return 0;
        csce_campaign_gate::Report r;
        if(!csce_campaign_gate::parse(campaign_snapshot,r)||r.host!=current_host)return 0;
        campaign_pending=std::string("CAMPAIGNMODE ")+(r.guard?"1 ":"0 ")+(desired?"1":"0");
        campaign_result.clear();return 1;
    }catch(...){return 0;}
}
int cst_campaign_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(campaign_result.empty())return 0;
        const int n=copy_world(campaign_result,output,capacity);
        if(n>0)campaign_result.clear();
        return n;
    }catch(...){return -1;}
}

int cst_teamplay_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        party_enabled=true;teamplay_enabled=true;
        if(teamplay_snapshot.empty()||Clock::now()-teamplay_received>seconds(3))return 0;
        return copy_world(teamplay_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_teamplay_signal(unsigned long long epoch,int signal){
    try{
        if(signal<0||signal>4)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!teamplay_enabled||teamplay_busy||!teamplay_pending.empty())return 0;
        teamplay_pending="TEAMSIGNAL "+std::to_string(signal);teamplay_result.clear();
        return 1;
    }catch(...){return 0;}
}
int cst_teamplay_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;
        output[0]=0;std::lock_guard<std::mutex> l(data);
        if(teamplay_result.empty())return 0;
        const int n=copy_world(teamplay_result,output,capacity);
        if(n>0)teamplay_result.clear();
        return n;
    }catch(...){return -1;}
}

int cst_checkpoint_history(){
    try{
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending||checkpoint.pending)return 0;
        checkpoint.reset();checkpoint.history_only=true;
        checkpoint.result="QUEUED";checkpoint.pending=true;return 1;
    }catch(...){return 0;}
}
int cst_checkpoint_fetch_revision(unsigned long long revision,const char* path){
    try{
        if(!revision||!path||!*path)return 0;
        std::filesystem::path target(path);
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending||checkpoint.pending)return 0;
        checkpoint.reset();checkpoint.selected_revision=revision;
        checkpoint.path=std::move(target);checkpoint.result="QUEUED";checkpoint.pending=true;
        return 1;
    }catch(...){return 0;}
}

int cst_pose_actor(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation){
    try{
        if(stop||!level||!token(level)||!faction||!csce::token(faction)||alive>1||
           native_id>=65535||!incarnation||incarnation>9007199254740991ULL||
           !csce::coord(x)||!csce::coord(y)||!csce::coord(z)||!csce::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEACTOR "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '
            <<motion<<' '<<outfit<<' '<<faction<<' '<<alive<<' '<<native_id<<' '<<incarnation;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}

int cst_pose_replica(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation){
    try{
        if(stop||!level||!token(level)||!faction||!csce::token(faction)||alive>1||
           native_id>=65535||!incarnation||incarnation>9007199254740991ULL||
           !csce::coord(x)||!csce::coord(y)||!csce::coord(z)||!csce::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEACTOR2 "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '
            <<motion<<' '<<outfit<<' '<<faction<<' '<<alive<<' '<<native_id<<' '<<incarnation;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}
int cst_remote_replicas(const char* level,CstReplicaPresence* output,unsigned capacity){
    static_assert(sizeof(CstReplicaPresence)==152,"CST presence ABI mismatch");
    try{
        if(!level||!token(level)||(!output&&capacity))return -1;
        std::lock_guard<std::mutex> l(data);auto visible=players.visible(level,now_seconds());
        visible.erase(std::remove_if(visible.begin(),visible.end(),[](const auto& p){
            return !p.binding||!p.incarnation||!p.alive;
        }),visible.end());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i){
            const auto& p=visible[i];auto& o=output[i];o={};
            o.id=p.id;o.x=p.x;o.y=p.y;o.z=p.z;o.yaw=p.yaw;o.motion=p.motion;o.outfit=p.outfit;o.alive=p.alive;o.binding=p.binding;o.incarnation=p.incarnation;
            std::memcpy(o.name,p.name.c_str(),p.name.size()+1);
            std::memcpy(o.faction,p.faction.c_str(),p.faction.size()+1);
        }
        return static_cast<int>(n);
    }catch(...){return -1;}
}

// UI actions use the existing joined socket and party generation.
int cst_lobby_read(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        lobby_enabled=true;
        if(lobby_snapshot.empty()||Clock::now()-lobby_received>seconds(3))return 0;
        return copy_world(lobby_snapshot,output,capacity);
    }catch(...){return -1;}
}
int cst_lobby_action(unsigned long long epoch,int action){
    try{
        if(action<0||action>3)return 0;
        std::lock_guard<std::mutex> l(data);
        if(!cst_ui_session_locked(epoch,true)||!story_enabled||!lobby_enabled||lobby_busy||
           !lobby_pending.empty()||!lobby_result.empty()||lobby_snapshot.empty()||
           Clock::now()-lobby_received>seconds(3))return 0;
        csce_lobby::View v;
        if(!csce_lobby::decode(lobby_snapshot,v)||v.self!=current_self||v.host!=current_host)return 0;
        if(action>=2&&current_self!=current_host)return 0;
        if(action==2&&!v.can_start())return 0;
        const auto revision=std::to_string(v.revision);
        lobby_pending=action==2?"LOBBYSTART "+revision:action==3?"LOBBYREOPEN "+revision:
            "LOBBYREADY "+revision+(action?" 1":" 0");
        return 1;
    }catch(...){return 0;}
}
int cst_lobby_result(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(lobby_result.empty())return 0;
        const int n=copy_world(lobby_result,output,capacity);
        if(n>0)lobby_result.clear();return n;
    }catch(...){return -1;}
}

int cst_combat_recent(char* output,unsigned capacity){
    try{
        if(!output||!capacity)return -1;output[0]=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending)return 0;
        combat_requested=Clock::now();
        if(combat_recent.empty()||Clock::now()-combat_received>seconds(2))return 0;
        return copy_world(combat_recent,output,capacity);
    }catch(...){return -1;}
}

int cst_pose_appearance(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation,const char* appearance){
    try{
        if(!appearance||!csce_equipment::valid_presentation(appearance)||stop||!level||!token(level)||!faction||!csce::token(faction)||alive>1||
           native_id>=65535||!incarnation||incarnation>9007199254740991ULL||
           !csce::coord(x)||!csce::coord(y)||!csce::coord(z)||!csce::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEACTOR4 "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '
            <<motion<<' '<<outfit<<' '<<faction<<' '<<alive<<' '<<native_id<<' '<<incarnation<<' '<<appearance;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}
int cst_remote_appearance(const char* level,CstAppearancePresence* output,unsigned capacity){
    static_assert(sizeof(CstAppearancePresence)==320,"CST presence ABI mismatch");
    try{
        if(!level||!token(level)||(!output&&capacity))return -1;
        std::lock_guard<std::mutex> l(data);auto visible=players.visible(level,now_seconds());
        visible.erase(std::remove_if(visible.begin(),visible.end(),[](const auto& p){
            return !p.binding||!p.incarnation||!p.alive;
        }),visible.end());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i){
            const auto& p=visible[i];auto& o=output[i];o={};
            o.id=p.id;o.x=p.x;o.y=p.y;o.z=p.z;o.yaw=p.yaw;o.motion=p.motion;o.outfit=p.outfit;o.alive=p.alive;o.binding=p.binding;o.incarnation=p.incarnation;
            const auto& appearance=p.appearance;
            if(!csce_equipment::valid_presentation(appearance))return -1;
            std::memcpy(o.appearance,appearance.c_str(),appearance.size()+1);
            std::memcpy(o.name,p.name.c_str(),p.name.size()+1);
            std::memcpy(o.faction,p.faction.c_str(),p.faction.size()+1);
        }
        return static_cast<int>(n);
    }catch(...){return -1;}
}

int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample){
    try{
        std::lock_guard<std::mutex> l(data);
        if(!output||!capacity||!sample)return -1;
        *sample=0;output[0]=0;
        if(stop||!current_self||!current_host||story_snapshot.empty()||
           Clock::now()-story_received>milliseconds(1200)||!story_sample_serial)return 0;
        std::string fresh=story_snapshot;
        const auto evidence=fresh.rfind(" H ");
        if(evidence!=std::string::npos){
            std::istringstream trailer(fresh.substr(evidence+3));
            uint64_t observation=0;unsigned age=0;
            const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-story_received).count();
            if(!(trailer>>observation>>age)||!observation||age>4000||elapsed<0||
               !csce_story::end(trailer))return 0;
            const auto effective=(std::min)(int64_t(4000),int64_t(age)+elapsed);
            fresh.resize(evidence);
            fresh+=" H "+std::to_string(observation)+" "+std::to_string(effective);
        }
        const int result=copy_world(fresh,output,capacity);
        if(result>0)*sample=story_sample_serial;
        return result;
    }catch(...){return -1;}
}

// Explicit, bounded UI requests use the established bridge connection.
int cst_give_submit(const char* raw,uint64_t* serial){
    try{
        if(!raw||!serial)return 0;
        *serial=0;
        std::string command(raw);
        if(!csce_give_client::command(command))return 0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending||give_busy||
           give_serial>=csce_give_client::max_identity)return 0;
        give_pending=std::move(command);give_result.clear();
        give_gen=inv_generation;give_self=current_self;give_at=Clock::now();
        give_active=++give_serial;give_busy=true;*serial=give_active;return 1;
    }catch(...){return 0;}
}
int cst_give_read(uint64_t serial,char* output,unsigned capacity,unsigned* self){
    try{
        if(!serial||!output||!capacity||!self)return -1;
        output[0]=0;*self=0;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||hide_pending||serial!=give_active||
           give_gen!=inv_generation||give_self!=current_self)return -1;
        if(give_busy)return Clock::now()-give_at>std::chrono::seconds(8)?-1:0;
        if(give_result.empty()||Clock::now()-give_result_at>std::chrono::seconds(5))return -1;
        const int n=copy_world(give_result,output,capacity);
        if(n>0){*self=give_self;give_result.clear();give_active=0;}
        return n;
    }catch(...){return -1;}
}

int cst_give_work(const char* request,char* output,unsigned capacity){
    try{
        if(!request||!output||!capacity)return -1;
        const std::string q(request);
        if(q.size()>200||(q.rfind("NATIVEGIVEWORK ",0)!=0&&q.rfind("NATIVEGIVERECEIPT ",0)!=0)||
           q.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")!=std::string::npos)return -1;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending)return -1;
        delivery_request=q;
        const auto now=Clock::now();
        if(!csce_delivery::reply_matches(q,delivery_answered,
            now>=delivery_reply_at&&now-delivery_reply_at<=std::chrono::seconds(3))){
            delivery_reply.clear();delivery_answered.clear();output[0]=0;return 0;
        }
        const int n=copy_world(delivery_reply,output,capacity);
        delivery_reply.clear();delivery_answered.clear();
        return n;
    }catch(...){return -1;}
}
