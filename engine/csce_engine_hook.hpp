#pragma once
// Included by Level.cpp AFTER its normal engine headers. Windows x64 only.
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
#include <windows.h>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <cstdint>
#include <cmath>
#include "csce_actor_profile.hpp"
#include "csce_world_adapter.hpp"
#include "csce_npc_replica.hpp"
#include "entity_alive.h"
#include "xrEngine/Render.h"
#include "xrEngine/GameFont.h"
#include "Include/xrRender/KinematicsAnimated.h"
#include "Include/xrRender/Kinematics.h"
#include "xrEngine/IRenderable.h"
#include "Include/xrRender/RenderVisual.h"
#include "xrCDB/ISpatial.h"
namespace csce_engine {
using Start = int (*)(const char*, unsigned, const char*);
using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned);
using Status = int (*)(char*,unsigned);
using WorldEnable = int (*)(int);
using WorldRole = int (*)();
using WorldSubmit = int (*)(const char*);
using Stop = void (*)();
using Clear = int (*)();
struct Remote { std::uint32_t id; float x,y,z,yaw; std::uint32_t motion,outfit; char name[49]; };
static_assert(sizeof(Remote)==80,"CST ABI mismatch");
using Remotes = int (*)(const char*,Remote*,unsigned);
// Experimental, render-only proxy: never enters Objects or the A-Life registry.
class Proxy final : public SpatialBase, public RenderableBase {
    bool registered=false;
    csce_profile::AnimationState animation;
    const csce_profile::Profile& profile;
    bool animate;
public:
    const unsigned outfit;
    Remote last{};
    bool ready() const { return renderable.visual!=nullptr && registered; }
    Proxy(ISpatial_DB& space, IRenderVisual* source, const csce_profile::Profile& cfg, unsigned style, bool anim):SpatialBase(space),profile(cfg),animate(anim),outfit(style) {
        if(!cfg.model.empty() && FS.exist("$game_meshes$",cfg.model.c_str()))
            renderable.visual=GEnv.Render->model_Create(cfg.model.c_str());
        if(!renderable.visual && source) renderable.visual=GEnv.Render->model_Duplicate(source);
        spatial.type=STYPE_RENDERABLE;
    }
    ~Proxy() override { if(registered) spatial_unregister(); }
    IRenderable* dcast_Renderable() override { return this; }
    void renderable_Render(u32 context, IRenderable* root) override {
        if(renderable.visual) GEnv.Render->add_Visual(context,root,renderable.visual,renderable.xform);
    }
    void move(const Remote& p) {
        if(!renderable.visual) return;
        last=p;
        if(animate) {
            if(auto* anim=renderable.visual->dcast_PKinematicsAnimated()) {
                animation.update(p.motion,profile,[&](const std::string& name){
                    const auto id=anim->ID_Cycle_Safe(name.c_str());
                    if(!id.valid()) { Msg("[CSCE] missing cycle %s",name.c_str()); return false; }
                    return anim->PlayCycle(id,TRUE)!=nullptr;
                });
                anim->UpdateTracks();
                if(auto* bones=renderable.visual->dcast_PKinematics()) {
                    bones->CalculateBones_Invalidate(); bones->CalculateBones();
                }
            }
        }
        Fvector pos; pos.set(p.x,p.y,p.z);
        renderable.xform.rotateY(p.yaw);
        renderable.xform.c=pos;
        auto& sphere=renderable.visual->getVisData().sphere;
        Fvector center; renderable.xform.transform_tiny(center,sphere.P);
        spatial.sphere.set(center,sphere.R);
        if(!registered) { spatial_register(); registered=true; } else spatial_move();
    }
};
struct Hook {
    HMODULE module=nullptr;
    Tick tick=nullptr; Status status=nullptr; Stop stop=nullptr;
    Status world_read=nullptr, world_status=nullptr;
    WorldRole world_role=nullptr; WorldSubmit world_submit=nullptr;
    bool capture_world=false, npc_visuals=false; csce_adapter::Replica replica;
    csce_npc::Tracks npc_tracks;
    std::array<csce_profile::Profile,2> npc_profiles;
    std::map<unsigned,std::unique_ptr<Proxy>> npc_proxies;
    std::map<unsigned,unsigned> npc_failed;
    std::string npc_map;
    unsigned npc_owner=0;
    void clear_npc() { npc_proxies.clear(); npc_failed.clear(); npc_tracks.clear(); npc_map.clear(); npc_owner=0; }
    static double seconds(std::chrono::steady_clock::time_point now) {return std::chrono::duration<double>(now.time_since_epoch()).count();}
    std::chrono::steady_clock::time_point next_world{};
    Remotes remotes=nullptr; Clear clear=nullptr; unsigned outfit=0;
    bool attempted=false, visuals=false, animate=false, labels=false;
    csce_profile::Profiles profiles;
    std::unique_ptr<CGameFont> font;
    static std::string env(const std::string& key) {
        char value[192]{}; auto n=GetEnvironmentVariableA(key.c_str(),value,sizeof(value));
        return n && n<sizeof(value)?std::string(value):std::string();
    }
    void configure_profiles() {
        const char* states[]={"IDLE","WALK","RUN","SPRINT","CROUCH","AIR","CLIMB"};
        for(unsigned i=0;i<profiles.size();++i) {
            auto prefix="CST_MODEL_"+std::to_string(i);
            auto model=env(prefix);
            profiles[i].model=csce_profile::safe_asset(model,true)?model:std::string();
            for(unsigned j=0;j<7;++j) {
                auto name=env("CST_ANIM_"+std::to_string(i)+"_"+states[j]);
                profiles[i].cycles[j]=csce_profile::safe_asset(name,false)?name:std::string();
            }
        }
    }
    void render_labels() {
        if(!labels || proxies.empty() || Device.IsAnselActive) return;
        if(!font) {
            if(!pSettings || !pSettings->section_exist("hud_font_medium")) return;
            font.reset(new CGameFont("hud_font_medium"));
        }
        font->SetColor(0xff9ee7ff);
        for(const auto& entry:proxies) {
            const auto& proxy=*entry.second;
            if(!proxy.ready()) continue;
            const auto& p=proxy.last;
            Fvector at; at.set(p.x,p.y+(p.motion==4?1.3f:1.9f),p.z);
            if(at.distance_to_sqr(Device.vCameraPosition)>25.f*25.f) continue;
            const auto& m=Device.mFullTransform;
            csce_profile::ScreenPoint pt;
            if(!csce_profile::project(at.x*m._11+at.y*m._21+at.z*m._31+m._41,
                at.x*m._12+at.y*m._22+at.z*m._32+m._42,
                at.x*m._13+at.y*m._23+at.z*m._33+m._43,
                at.x*m._14+at.y*m._24+at.z*m._34+m._44,pt)) continue;
            // Screen-space diagnostic labels; no geometry occlusion yet.
            font->Out((pt.x+1.f)*0.5f*Device.dwWidth-font->SizeOf_(p.name)*0.5f,
                (pt.y+1.f)*0.5f*Device.dwHeight,"%s",p.name);
        }
        font->OnRender();
    }
    std::map<unsigned,std::unique_ptr<Proxy>> proxies;
    std::chrono::steady_clock::time_point next{}, next_log{};
    void shutdown() {
        proxies.clear(); clear_npc(); font.reset();
        if(stop) stop();
        if(module) FreeLibrary(module);
        module=nullptr; tick=nullptr; status=nullptr; world_read=nullptr; world_status=nullptr; world_role=nullptr; world_submit=nullptr; capture_world=false; npc_visuals=false; npc_profiles={}; replica.clear(); next_world={}; stop=nullptr; remotes=nullptr; clear=nullptr; attempted=false; visuals=false;
        next={}; next_log={}; animate=false; labels=false; outfit=0; profiles={};
    }
    void setup() {
        attempted=true;
        char enabled[8]{};
        visuals=GetEnvironmentVariableA("CST_VISUALS",enabled,sizeof(enabled))==1 && enabled[0]=='1';
        animate=env("CST_ANIMATIONS")=="1"; labels=env("CST_LABELS")=="1";
        configure_profiles();
        // Explicit opt-in; regular single-player does not load the DLL.
        char ip[64]{}, player[64]{}, port_text[16]{};
        DWORD ni=GetEnvironmentVariableA("CST_IP",ip,sizeof(ip));
        DWORD nn=GetEnvironmentVariableA("CST_NAME",player,sizeof(player));
        DWORD np=GetEnvironmentVariableA("CST_PORT",port_text,sizeof(port_text));
        if(!ni||ni>=sizeof(ip)||!nn||nn>=sizeof(player)) return;
        unsigned long port=27040;
        if(np) { if(np>=sizeof(port_text)) return; char* end=nullptr; port=std::strtoul(port_text,&end,10); if(*end||!port||port>65535) return; }
        // Load only the bridge placed beside xrGame.dll, not a search-path DLL.
        HMODULE own=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&attempted),&own)) return;
        // attempted is in a static Hook allocated in xrGame's image.
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(own,path,32768);
        if(!n||n>=32768) return;
        while(n && path[n-1]!=L'\\' && path[n-1]!=L'/') --n;
        constexpr wchar_t leaf[]=L"csce_bridge.dll";
        if(!n || n+sizeof(leaf)/sizeof(wchar_t)>32768) return;
        std::memcpy(path+n,leaf,sizeof(leaf));
        module=LoadLibraryW(path);
        if(!module) { Msg("[CSCE] csce_bridge.dll not loaded"); return; }
        auto start=reinterpret_cast<Start>(GetProcAddress(module,"cst_start"));
        tick=reinterpret_cast<Tick>(GetProcAddress(module,"cst_pose"));
        status=reinterpret_cast<Status>(GetProcAddress(module,"cst_status"));
        stop=reinterpret_cast<Stop>(GetProcAddress(module,"cst_stop"));
        remotes=reinterpret_cast<Remotes>(GetProcAddress(module,"cst_remote_poses"));
        clear=reinterpret_cast<Clear>(GetProcAddress(module,"cst_clear_pose"));
        char style[8]{}; if(GetEnvironmentVariableA("CST_OUTFIT",style,sizeof(style))==1 && style[0]>='0' && style[0]<='3') outfit=style[0]-'0';
        if(!clear||!start||!tick||!status||!stop||!remotes||!start(ip,static_cast<unsigned>(port),player)) {
            Msg("[CSCE] bridge initialization failed"); shutdown(); attempted=true; return;
        }
        capture_world=env("CST_ALIFE_CAPTURE")=="1";
        npc_visuals=env("CST_NPC_VISUALS")=="1";
        for(unsigned i=0;i<2;++i) {
            const std::string prefix=i==0?"CST_NPC_":"CST_MUTANT_";
            auto model=env(prefix+"MODEL");
            if(csce_profile::safe_asset(model,true)) npc_profiles[i].model=model;
            const char* cycles[]={"IDLE","WALK","RUN"};
            for(unsigned j=0;j<3;++j) {auto name=env(prefix+cycles[j]); if(csce_profile::safe_asset(name,false)) npc_profiles[i].cycles[j]=name;}
        }
        if(capture_world || npc_visuals || env("CST_WORLD_DIAGNOSTICS")=="1") {
            auto enable=reinterpret_cast<WorldEnable>(GetProcAddress(module,"cst_world_enable"));
            auto read=reinterpret_cast<Status>(GetProcAddress(module,"cst_world_read"));
            world_role=reinterpret_cast<WorldRole>(GetProcAddress(module,"cst_world_role"));
            world_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_world_status"));
            world_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_world_submit"));
            if(enable && read && enable(1)) world_read=read;
            else Msg("[CSCE] world diagnostics unavailable");
        }
        Msg("[CSCE] network bridge started");
    }
    void world_frame(CLevel& level,const char* map,std::chrono::steady_clock::time_point now) {
        if(!world_role || !world_read) return;
        const int role=world_role();
        if(role!=1) {replica.clear(); clear_npc();}
        if(now<next_world) return;
        next_world=now+(role==2?std::chrono::milliseconds(1000):std::chrono::milliseconds(250));
        if(role==2 && capture_world && world_submit) {
            std::vector<csce_adapter::Entity> records;
            for(u32 i=0;i<level.Objects.o_count();++i) {
                auto* object=level.Objects.o_get_by_iterator(i);
                auto* e=smart_cast<CEntityAlive*>(object);
                if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
                const auto& p=e->Position();
                // ID zero is valid in X-Ray; reserve wire ID zero by offsetting all IDs.
                records.push_back({unsigned(e->ID())+1,e->human_being()?"npc":"mutant",map,"team_"+std::to_string(e->g_Team()),p.x,p.y,p.z,e->g_Alive()?1u:0u});
            }
            auto batch=csce_adapter::capture(map,level.GetGameTime(),std::move(records));
            if(batch.empty()) Msg("[CSCE] capture skipped (invalid scope or over limit)");
            else if(world_submit(batch.c_str())) Msg("[CSCE] local A-Life snapshot queued");
        } else if(role==1) {
            char snapshot[csce_adapter::capacity]{}; int n=world_read(snapshot,sizeof(snapshot));
            if(n<=0) {replica.clear();clear_npc();return;}
            csce_adapter::Changes changes;
            if(replica.apply(snapshot,map,changes)) {
                if(npc_owner!=replica.owner || npc_map!=map) {clear_npc();npc_owner=replica.owner;npc_map=map;}
                if(npc_tracks.update(replica,seconds(now))) Msg("[CSCE] NPC replica records=%u added=%u removed=%u updated=%u",unsigned(replica.records.size()),changes.added,changes.removed,changes.updated);
            }
        }
    }
    void npc_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!npc_visuals) return;
        if(!world_role || world_role()!=1 || !actor.GetSpatialData().space) {clear_npc();return;}
        auto poses=npc_tracks.visible(map,seconds(now));
        std::vector<csce_adapter::Entity> local;
        if(!poses.empty()) for(u32 i=0;i<level.Objects.o_count();++i) {
            auto* object=level.Objects.o_get_by_iterator(i);
            auto* e=smart_cast<CEntityAlive*>(object);
            if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
            const auto& p=e->Position();
            local.push_back({unsigned(e->ID())+1,e->human_being()?"npc":"mutant",map,"local",p.x,p.y,p.z,e->g_Alive()?1u:0u});
        }
        std::map<unsigned,bool> keep;
        for(const auto& pose:poses) {
            const auto& e=pose.entity;
            if(csce_npc::suppressed(pose,local)) continue;
            const unsigned style=e.kind=="npc"?0u:1u;
            const auto& cfg=npc_profiles[style];
            if(cfg.model.empty() || !FS.exist("$game_meshes$",cfg.model.c_str())) continue;
            keep[e.id]=true;
            auto& proxy=npc_proxies[e.id];
            if(proxy && proxy->outfit!=style) proxy.reset();
            if(!proxy) {
                auto failed=npc_failed.find(e.id);
                if(failed!=npc_failed.end()&&failed->second==style) continue;
                proxy.reset(new Proxy(*actor.GetSpatialData().space,nullptr,cfg,style,animate));
            }
            Remote p{};p.id=e.id;p.x=e.x;p.y=e.y;p.z=e.z;p.yaw=pose.yaw;p.motion=pose.motion;p.outfit=style;
            proxy->move(p);
            if(!proxy->ready()) {npc_failed[e.id]=style;proxy.reset();}
        }
        for(auto it=npc_proxies.begin();it!=npc_proxies.end();) {
            if(!keep.count(it->first)) it=npc_proxies.erase(it);else ++it;
        }
        for(auto it=npc_failed.begin();it!=npc_failed.end();) {
            if(!keep.count(it->first)) it=npc_failed.erase(it);else ++it;
        }
    }
    void frame(CLevel& level) {
        if(GEnv.isDedicatedServer || !level.game || !level.game_configured || !IsGameTypeSingle()) { proxies.clear(); clear_npc(); replica.clear(); if(clear) clear(); return; }
        auto* actor=smart_cast<CActor*>(level.CurrentEntity());
        if(!actor) { proxies.clear(); clear_npc(); replica.clear(); if(clear) clear(); return; }
        auto map=level.name(); if(!map.c_str()||!map.c_str()[0]) { proxies.clear(); clear_npc(); replica.clear(); if(clear) clear(); return; }
        if(!attempted) setup();
        if(!tick) return;
        auto now=std::chrono::steady_clock::now();
        if(now>=next) {
            next=now+std::chrono::milliseconds(100);
            const auto& p=actor->Position();
            const auto& d=actor->XFORM().k;
            const auto state=actor->MovingState();
            unsigned motion=0;
            if(state & (mcJump|mcFall)) motion=5;
            else if(state & mcClimb) motion=6;
            else if(state & mcCrouch) motion=4;
            else if(state & mcSprint) motion=3;
            else if(state & mcAnyMove) motion=(state & mcAccel)?2:1;
            tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit);
        }
        world_frame(level,map.c_str(),now);
        npc_frame(level,*actor,map.c_str(),now);
        Remote peers[3]{}; int count=remotes(map.c_str(),peers,3);
        if(count<0) count=0;
        if(visuals && actor->GetRenderData().visual && actor->GetSpatialData().space) {
            for(auto it=proxies.begin();it!=proxies.end();) {
                bool present=false; for(int i=0;i<count;++i) if(peers[i].id==it->first) present=true;
                if(!present) it=proxies.erase(it); else ++it;
            }
            for(int i=0;i<count;++i) {
                auto& proxy=proxies[peers[i].id];
                if(proxy && proxy->outfit!=peers[i].outfit) proxy.reset();
                if(!proxy && peers[i].outfit<profiles.size()) proxy.reset(new Proxy(*actor->GetSpatialData().space,actor->GetRenderData().visual,profiles[peers[i].outfit],peers[i].outfit,animate));
                if(!proxy) continue;
                proxy->move(peers[i]);
            }
        } else proxies.clear();
        if(now>=next_log) {
            for(int i=0;i<count;++i) Msg("[CSCE] peer %s motion=%u outfit=%u yaw=%.2f",peers[i].name,peers[i].motion,peers[i].outfit,peers[i].yaw);
            Msg("[CSCE] remote players on map: %d; visual preview: %d",count,visuals?1:0);
            next_log=now+std::chrono::seconds(2);
            char buffer[8192]{}; status(buffer,sizeof(buffer)); Msg("[CSCE] %s",buffer);
            if(world_read) {
                if(world_status) { char result[128]{}; if(world_status(result,sizeof(result))>=0) Msg("[CSCE] world status=%s role=%d",result,world_role?world_role():0); }
                char snapshot[csce_adapter::capacity]{};
                if(world_read(snapshot,sizeof(snapshot))>0) {
                    // Log only header; do not apply remote data to local A-Life yet.
                    if(auto* end=std::strchr(snapshot,'|')) *end=0;
                    Msg("[CSCE] %s",snapshot);
                }
            }
        }
    }
};
static Hook hook;
inline void frame(CLevel& level) { hook.frame(level); }
inline void shutdown() { hook.shutdown(); }
inline void render() { hook.render_labels(); }
}
#else
namespace csce_engine { inline void frame(CLevel&) {} inline void shutdown() {} inline void render() {} }
#endif
