#pragma once
// Included by Level.cpp AFTER its normal engine headers. Windows x64 only.
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
#include <windows.h>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <map>
#include <algorithm>
#include <initializer_list>
#include <memory>
#include <cstdint>
#include <cmath>
#include "csce_actor_profile.hpp"
#include "csce_exit_token.hpp"
#include "csce_player_presence.hpp"
#include "csce_party.hpp"
#include "csce_peer_markers.hpp"
#include "csce_native_player_lifetime.hpp"
#include "csce_player_equipment.hpp"
#include "inventory_item.h"
#include "csce_native_inventory.hpp"
#include "CharacterPhysicsSupport.h"
#include "xrEngine/CameraBase.h"
#include "csce_teamplay.hpp"
#include "csce_native_ui.hpp"
#include "csce_lobby.hpp"
#include "csce_combat_view.hpp"
#include "character_info.h"
#include "ai/stalker/ai_stalker.h"
#include "stalker_movement_manager_smart_cover.h"
#include "csce_world_adapter.hpp"
#include "csce_session.hpp"
#include "csce_interactions.hpp"
#include "csce_dynamic_world.hpp"
#include "csce_world_items.hpp"
#include "csce_environment_sync.hpp"
#include "csce_engine_opt.hpp"
#include "Artefact.h"
#include "csce_story.hpp"
#include "csce_quest_execution.hpp"
#include "alife_registry_wrappers.h"
#include "csce_cutscene.hpp"
#include "csce_dialogue.hpp"
#include "csce_quest_progress.hpp"
std::uint64_t cst_quest_generation();
csce_dialogue::Sample cst_talk_sample();
void cst_talk_close();
void cst_talk_display(const csce_dialogue::Sample& s);
csce_dialogue::Choice cst_talk_clicked_sample();
std::string cst_talk_choice_text(const std::string& key);
void cst_talk_choice_reset();
csce_cutscene::Sample cst_camera_sample();
void cst_camera_reset();
void cst_camera_follow_reset();
void cst_camera_follow_update(bool guest,const csce_cutscene::View& view);
#include "csce_campaign_sync.hpp"
#include "csce_campaign_gate.hpp"
#include "csce_native_npc.hpp"
#include "xrCore/csce_shutdown_trace.hpp"
#include "csce_npc_binding.hpp"
#include "ai/stalker/ai_stalker.h"
#include "stalker_animation_manager.h"
#include "sound_player.h"
#include "csce_spawn_profile.hpp"
#include "csce_population.hpp"
#include "csce_alife_expansion.hpp"
#include "csce_shared_world.hpp"
#include "csce_zone_mailbox.hpp"
#include "csce_runtime_win.hpp"
#include "csce_profile_fs.hpp"
bool cst_profile_verified();
#include "level_changer.h"
#include "xrAICore/Navigation/level_graph.h"
#include "ai_space.h"
#include "xrAICore/Navigation/game_graph.h"
extern xr_vector<CLevelChanger*> g_lchangers;
#include "InventoryOwner.h"
#include "movement_manager.h"
#include "CustomMonster.h"
#include "PhysicObject.h"
#include "CustomZone.h"
#include "InventoryBox.h"
#include "ActorCondition.h"
#include "Inventory.h"
#include "eatable_item.h"
#include "csce_native_stash.hpp"
bool cst_spawn_stash_item(CLevel&,const char*,const Fvector&,u32,u16,const char*);
#include "inventory_item.h"
#include "GametaskManager.h"
#include "GameTask.h"
#include "xrEngine/Environment.h"
#include "xrEngine/IGame_Persistent.h"
#include "csce_npc_replica.hpp"
#include "entity_alive.h"
#include "xrEngine/Render.h"
#include "xrEngine/GameFont.h"
#include "Include/xrRender/KinematicsAnimated.h"
#include "Include/xrRender/Kinematics.h"
#include "xrEngine/IRenderable.h"
#include "Include/xrRender/RenderVisual.h"
#include "xrCDB/ISpatial.h"
#include "GameObject.h"
#include "xrServer.h"
#include "xrEngine/xr_collide_form.h"
#include "PhysicsShellHolder.h"
#include "attachable_item.h"
#include "csce_native_remote_object.inc"
#include "csce_give_item.hpp"
u16 cst_give_spawn(CLevel&,const csce_delivery::Item&,const char*,const Fvector&,u32,u16);
namespace csce_engine {
using Start = int (*)(const char*, unsigned, const char*);
using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned,unsigned,unsigned long long,const char*);
using Status = int (*)(char*,unsigned);
using WorldEnable = int (*)(int);
using WorldRole = int (*)();
using WorldSubmit = int (*)(const char*);
using Stop = void (*)();
using Clear = int (*)();
struct Remote { std::uint32_t id; float x,y,z,yaw; std::uint32_t motion,outfit; char name[49],faction[49]; std::uint32_t alive; std::uint64_t binding,incarnation; char appearance[161]; };
static_assert(sizeof(Remote)==320,"CST appearance ABI mismatch");
using Remotes = int (*)(const char*,Remote*,unsigned);
// Experimental, render-only proxy: never enters Objects or the A-Life registry.
class Proxy final : public SpatialBase, public RenderableBase {
    bool registered=false;
    csce_profile::AnimationState animation;
    const csce_profile::Profile profile;
    bool animate;
    bool player_model;
    bool pose_initialized=false;
    unsigned previous_motion=7;
    bool play_first(IKinematicsAnimated& anim,std::initializer_list<const char*> names,bool mix,const char* part) {
        for(const auto* name:names) {
            const auto id=anim.ID_Cycle_Safe(name);
            if(!id.valid()) continue;
            if(anim.PlayCycle(id,mix?TRUE:FALSE)) {
                Msg("[CSCE] player pose %s: %s",part,name);
                return true;
            }
        }
        Msg("[CSCE] player pose missing: %s",part);
        return false;
    }
    void update_player_pose(IKinematicsAnimated& anim,unsigned motion) {
        if(!animate) motion=0;
        if(motion>6) motion=0;
        if(motion==3)motion=2; // run/sprint share the same verified leg cycle
        const bool crouched=motion==4;
        const bool posture_changed=!pose_initialized || ((previous_motion==4)!=crouched);
        if(posture_changed) {
            if(crouched)
                play_first(anim,{"cr_torso_0_idle_0","cr_torso_0_aim_0","norm_torso_0_aim_0"},pose_initialized,"torso");
            else
                play_first(anim,{"norm_torso_0_idle_0","norm_torso_0_aim_0","norm_torso_1_idle_0"},pose_initialized,"torso");
        }
        if(!pose_initialized) play_first(anim,{"head_idle_0"},false,"head");
        if(!pose_initialized || previous_motion!=motion) {
            bool played=false;
            switch(motion) {
                case 1: played=play_first(anim,{"norm_walk_fwd_0","norm_idle_0"},pose_initialized,"walk"); break;
                case 2:
                case 3: played=play_first(anim,{"norm_run_fwd_0","norm_walk_fwd_0","norm_idle_0"},pose_initialized,"run"); break;
                case 4: played=play_first(anim,{"cr_idle_0","cr_idle_1","norm_idle_0"},pose_initialized,"crouch"); break;
                // Keep an upright idle for unverified jump/climb assets.
                default: played=play_first(anim,{"norm_idle_0","norm_idle_1"},pose_initialized,"legs"); break;
            }
            if(!played) Msg("[CSCE] no verified locomotion cycle for model %s",profile.model.c_str());
        }
        previous_motion=motion;
        pose_initialized=true;
    }
public:
    const unsigned outfit;
    const std::string& model_path()const{return profile.model;}
    Remote last{};
    bool native_render=false;
    bool ready() const { return renderable.visual!=nullptr && registered; }
    Proxy(ISpatial_DB& space, IRenderVisual* source, const csce_profile::Profile& cfg, unsigned style, bool anim,bool player=false):SpatialBase(space),profile(cfg),animate(anim),player_model(player),outfit(style) {
        if(!cfg.model.empty() && FS.exist("$game_meshes$",cfg.model.c_str()))
            renderable.visual=GEnv.Render->model_Create(cfg.model.c_str());
        // A first-person actor visual is not a suitable substitute for a third-person player.
        if(!renderable.visual && source && !player_model) renderable.visual=GEnv.Render->model_Duplicate(source);
        if(player_model) Msg("[CSCE] player model %s: %s",cfg.model.c_str(),renderable.visual?"loaded":"unavailable");
        spatial.type=STYPE_RENDERABLE;
    }
    ~Proxy() override { if(registered) spatial_unregister(); }
    IRenderable* dcast_Renderable() override { return this; }
    void renderable_Render(u32 context, IRenderable* root) override {
        if(renderable.visual&&!native_render) GEnv.Render->add_Visual(context,root,renderable.visual,renderable.xform);
    }
    bool creature_cycles(csce_profile::Profile& cfg) {
        if(!renderable.visual)return false;
        auto* anim=renderable.visual->dcast_PKinematicsAnimated();
        if(!anim)return false;
        auto pick=[&](std::initializer_list<const char*> names) {
            for(const auto* name:names)if(anim->ID_Cycle_Safe(name).valid())return std::string(name);
            return std::string{};
        };
        cfg.cycles[0]=pick({"stand_idle_0","stand_idle_1","stand_idle_","idle_0","idle"});
        if(cfg.cycles[0].empty())return false;
        cfg.cycles[1]=pick({"stand_walk_fwd_0","stand_walk_0","walk_fwd_0","walk_0"});
        cfg.cycles[2]=pick({"stand_run_fwd_0","stand_run_0","run_fwd_0","run_0"});
        return true;
    }
    void move(const Remote& p) {
        if(!renderable.visual) return;
        last=p;
        // A newly spawned animated skeleton has no active blend tracks.
        // Initialize idle legs/torso/head even when locomotion animation is disabled.
        if(auto* anim=renderable.visual->dcast_PKinematicsAnimated()) {
            if(player_model) update_player_pose(*anim,p.motion);
            else if(animate) animation.update(p.motion,profile,[&](const std::string& name){
                const auto id=anim->ID_Cycle_Safe(name.c_str());
                if(!id.valid()) { Msg("[CSCE] missing cycle %s",name.c_str()); return false; }
                return anim->PlayCycle(id,TRUE)!=nullptr;
            });
            if(player_model || animate) anim->UpdateTracks();
        }
        // Calculate the actual bones before the first render, including idle-only mode.
        if(auto* bones=renderable.visual->dcast_PKinematics()) {
            bones->CalculateBones_Invalidate(); bones->CalculateBones();
        }
        Fvector pos; pos.set(p.x,p.y,p.z);
        renderable.xform.rotateY(p.yaw);
        renderable.xform.c=pos;
        auto& sphere=renderable.visual->getVisData().sphere;
        Fvector center; renderable.xform.transform_tiny(center,sphere.P);
        spatial.sphere.set(center,sphere.R);
        if(!registered) {
            if(player_model) Msg("[CSCE] proxy placement id=%u world=(%.3f %.3f %.3f) center=(%.3f %.3f %.3f) radius=%.3f",
                p.id,pos.x,pos.y,pos.z,center.x,center.y,center.z,sphere.R);
            spatial_register(); registered=true;
        } else spatial_move();
    }
};
struct Hook {
    HMODULE module=nullptr;
    csce_engine_opt::Scratch world_scratch,zone_scratch,story_scratch,dynamic_scratch;
    csce_engine_opt::Timings perf_zone,perf_story,perf_dynamic;
#include "csce_travel_hook.inc"
    using CheckpointRequest = int(*)(int,const char*);
    CheckpointRequest checkpoint_request=nullptr;
    using CheckpointHistory=int(*)();
    using CheckpointRevision=int(*)(unsigned long long,const char*);
    CheckpointHistory checkpoint_history=nullptr;
    CheckpointRevision checkpoint_revision=nullptr;
    Status checkpoint_status=nullptr;
    using SceneSubmit=int(*)(const char*);
    SceneSubmit scene_submit=nullptr;
    Status scene_read=nullptr;
    std::string scene_notice="Host camera: waiting";
    void scene_frame(){
        if(!scene_submit||!scene_read||!world_role||!world_role()){
            ::cst_camera_follow_update(false,{});
            scene_notice="Host camera: waiting";return;
        }
        const auto local=::cst_camera_sample();
        scene_submit(csce_cutscene::fields(local).c_str());
        char result[csce_cutscene::wire_limit+1]{};csce_cutscene::View view;
        if(scene_read(result,sizeof(result))<=0||!csce_cutscene::decode(result,view)||!view.host){
            ::cst_camera_follow_update(false,{});
            scene_notice="Host camera: waiting";
        }else{
            ::cst_camera_follow_update(world_role()==1,view);
            scene_notice=csce_cutscene::status(csce_cutscene::compare(view,local));
        }
    }
    SceneSubmit dialogue_submit=nullptr;
    Status dialogue_read=nullptr;
    SceneSubmit dialogue_choice_submit=nullptr;
    Status dialogue_choice_read=nullptr;
    csce_dialogue::ChoiceView peer_choice;
    unsigned dialogue_host=0;
    std::uint64_t dialogue_revision=0;
    std::string dialogue_notice="Dialogue: waiting";
    csce_dialogue::Sample guest_dialogue_sent;
    std::chrono::steady_clock::time_point next_capture{};
    unsigned last_choice_sender=0;
    uint64_t last_choice_serial=0;
    csce_dialogue::Sample guest_dialogue_request(){
        csce_dialogue::Sample next;
        const auto talk=::cst_talk_sample();
        if(talk.active&&g_pGameLevel&&IsGameTypeSingle()&&g_actor&&replica.owner&&replica.level==talk.map){
            auto* obj=Level().Objects.net_Find(static_cast<u16>(talk.npc));
            auto* npc=smart_cast<CCustomMonster*>(obj);
            if(npc&&!smart_cast<CActor*>(obj)&&npc->g_Alive()&&
                npc->Position().distance_to_sqr(g_actor->Position())<=25.f){
                const auto local=describe(*npc,talk.map.c_str());
                unsigned count=0;
                for(const auto& row:replica.records){
                    const auto& remote=row.second;
                    if(remote.kind!="npc"||!remote.alive||remote.detail.story||
                       !remote.detail.extended||!csce_exp::identity(local,remote)||
                       !csce_npc_binding::compatible_profile(local.detail.profile,remote.detail.profile))continue;
                    if(!row.first||row.first>65536||row.first!=remote.id)continue;
                    ++count;next.active=true;next.npc=row.first-1;next.map=talk.map;
                    next.target_name=remote.detail.name;next.target_section=remote.detail.section;
                }
                if(count!=1)next={};
            }
        }
        next.revision=guest_dialogue_sent.revision;
        if(next.active&&(!next.revision||!next.valid())){
            // Revision zero is not a valid active sample; check on a temporary revision.
            next.revision=1;
            if(!next.valid())next={};
            next.revision=guest_dialogue_sent.revision;
        }
        if(csce_dialogue::fields(next)!=csce_dialogue::fields(guest_dialogue_sent))
            ++next.revision;
        guest_dialogue_sent=next;return next;
    }
    bool guest_dialogue_hold(const csce_dialogue::Sample& request){
        if(!request.active||request.target_name=="-"||!g_pGameLevel||!IsGameTypeSingle()||!g_actor||
           g_actor->IsTalking()||request.map!=Level().name().c_str())return false;
        auto* obj=Level().Objects.net_Find(static_cast<u16>(request.npc));
        auto* npc=smart_cast<CCustomMonster*>(obj);
        if(!npc||smart_cast<CActor*>(obj)||!npc->cst_can_follow())return false;
        const auto local=describe(*npc,request.map.c_str());
        if(local.kind!="npc"||!local.alive||local.detail.story||local.detail.flags||
            local.detail.name!=request.target_name||local.detail.section!=request.target_section||
            !ai().get_level_graph())return false;
        const auto& graph=ai().level_graph();
        const auto vertex=graph.vertex_id(npc->Position());
        if(!graph.valid_vertex_id(vertex)||!graph.inside(vertex,npc->Position()))return false;
        if(!npc->movement().cst_follow(vertex))return false;
        npc->cst_set_busy(true);
        // Once the native route settles, suppress competing local thinking.
        // Both the route and the hold expire without a fresh guest lease.
        npc->cst_host_idle(true,true);
        return true;
    }
    void dialogue_frame(){
        if(!dialogue_submit||!dialogue_read||!world_role||!world_role()){
            dialogue_notice="Dialogue: waiting";dialogue_host=0;dialogue_revision=0;return;
        }
        peer_choice={};
        if(dialogue_choice_submit&&dialogue_choice_read){
            dialogue_choice_submit(csce_dialogue::choice_fields(::cst_talk_clicked_sample()).c_str());
            char selected[csce_dialogue::wire_limit+1]{};
            csce_dialogue::ChoiceView received;
            if(dialogue_choice_read(selected,sizeof(selected))>0&&csce_dialogue::choice_decode(selected,received)&&
               received.sender&&g_pGameLevel&&received.choice.map==Level().name().c_str()){
                if(last_choice_sender!=received.sender||last_choice_serial!=received.choice.serial){
                    last_choice_sender=received.sender;last_choice_serial=received.choice.serial;
                    Msg("[CSCE dialogue choice] sender=%u serial=%llu key=%s",received.sender,
                        static_cast<unsigned long long>(received.choice.serial),received.choice.text.c_str());
                }
                peer_choice=received;
            }
        }
        if(world_role()==2)dialogue_submit(csce_dialogue::fields(::cst_talk_sample()).c_str());
        else dialogue_submit(csce_dialogue::fields(guest_dialogue_request()).c_str());
        char result[csce_dialogue::wire_limit+1]{};
        csce_dialogue::View view;
        if(dialogue_read(result,sizeof(result))<=0||!csce_dialogue::decode(result,view)||!view.host){
            dialogue_notice="Dialogue: waiting";return;
        }
        if(world_role()==2){
            dialogue_notice=guest_dialogue_hold(view.talk)?"Dialogue: guest NPC hold":"Dialogue: idle";
            return;
        }
        dialogue_notice=view.talk.active?(view.talk.speaker==2?"Dialogue: NPC speaking":view.talk.speaker==1?"Dialogue: host reply":"Dialogue: open"):"Dialogue: idle";
        if(dialogue_host!=view.host||dialogue_revision!=view.talk.revision){
            dialogue_host=view.host;dialogue_revision=view.talk.revision;
            if(world_role()==1)::cst_talk_display(view.talk);
        }
    }
    bool watching_checkpoint=false;
    void campaign_command(const char* args) {
        if(!checkpoint_request||!checkpoint_status){Msg("[CSCE campaign] Connect to a CSCE session.");return;}
        std::string cmd=args?args:"";
        if(cmd=="status"){
            char result[160]{};
            checkpoint_status(result,sizeof(result)); Msg("[CSCE campaign] %s",result);return;
        }
        if(cmd=="history"){
            if(checkpoint_history&&checkpoint_history()){
                watching_checkpoint=true;Msg("[CSCE campaign] History requested; check status.");
            }else Msg("[CSCE campaign] History unavailable or transfer pending.");
            return;
        }
        if(cmd.rfind("fetch ",0)==0){
            std::istringstream input(cmd.substr(6));unsigned long long rev=0;std::string extra;
            if(!(input>>rev)||!rev||input>>extra||cmd.substr(6).find_first_not_of("0123456789")!=std::string::npos){
                Msg("[CSCE campaign] Specify a positive revision from history.");return;
            }
            string_path path;FS.update_path(path,"$game_saves$","");
            if(checkpoint_revision&&checkpoint_revision(rev,path)){
                watching_checkpoint=true;Msg("[CSCE campaign] Historical checkpoint queued.");
            }else Msg("[CSCE campaign] Historical fetch unavailable or transfer pending.");
            return;
        }
        const bool publish=cmd.rfind("publish ",0)==0;
        if(!publish&&cmd!="fetch"){Msg("[CSCE campaign] publish <save name> | fetch [revision] | history | status");return;}
        std::string name=publish?cmd.substr(8):"";
        if(publish&&(name.empty()||name.size()>64||name.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")!=std::string::npos)){
            Msg("[CSCE campaign] Use a short save name with Latin letters, digits, spaces, - or _.");return;
        }
        string_path path;
        FS.update_path(path,"$game_saves$",publish?(name+".sav").c_str():"");
        if(checkpoint_request(publish?1:0,path)){
            watching_checkpoint=true;
            Msg("[CSCE campaign] Transfer queued. Use cst_campaign status for progress.");
        }else Msg("[CSCE campaign] Only the host publishes. Any connected player may fetch. Finish the current transfer first.");
    }
    void checkpoint_frame() {
        if(!watching_checkpoint||!checkpoint_status)return;
        char result[160]{};
        if(checkpoint_status(result,sizeof(result))<=0||std::strcmp(result,"QUEUED")==0||
            std::strncmp(result,"TRANSFER ",9)==0)return;
        watching_checkpoint=false;
        if(std::strncmp(result,"RECEIVED ",9)==0){
            FS.rescan_path(FS.get_path("$game_saves$")->m_Path,false);
            Msg("[CSCE campaign] Open Load Game and select %s",result+9);
        }else Msg("[CSCE campaign] %s",result);
    }
    Tick tick=nullptr; Status status=nullptr; Stop stop=nullptr;
    Status world_read=nullptr, world_status=nullptr;
    WorldRole world_role=nullptr; WorldSubmit world_submit=nullptr;
    bool capture_world=false, npc_visuals=false; csce_adapter::Replica replica;
    csce_npc::Tracks npc_tracks;
    std::array<csce_profile::Profile,2> npc_profiles;
    std::map<unsigned,csce_profile::Profile> npc_live_profiles;
    std::map<unsigned,std::unique_ptr<Proxy>> npc_proxies;
    std::vector<csce_adapter::Entity> npc_local;
    std::chrono::steady_clock::time_point npc_scan{};
    std::set<unsigned> npc_blocked;
    std::string npc_hud;
    bool native_npc=false;
    bool host_idle=false,health_sync=false,life_sync=false,busy_sync=false;
    csce_exp::Roster roster;
    csce_native::Gate expansion_gate;
    unsigned expanded_matched=0,idle_count=0,health_count=0,life_count=0,busy_count=0,pose_count=0;
    void expansion_command(const char*){
        if(!roster.owner){Msg("[CSCE A-Life] No current host roster");return;}
        Msg("[CSCE Shared World] %s",shared_report.detail().c_str());
        Msg("[CSCE A-Life] map=%s live=%u dead=%u ambiguous=%u busy=%u",roster.map.c_str(),roster.alive,roster.dead,roster.ambiguous,roster.busy);
        for(const auto& row:roster.squads)Msg("[CSCE A-Life] squad %s members=%u",row.first.c_str(),row.second);
        for(const auto& e:roster.events)Msg("[CSCE A-Life] %s %s",e.type.c_str(),e.key.c_str());
        Msg("[CSCE A-Life] matched=%u idle=%u health=%u life=%u busy=%u",expanded_matched,idle_count,health_count,life_count,busy_count);
    }
    csce_shared::Report shared_report;
    void expansion_frame(CLevel& level,CActor& actor,const char* map){
        if(!world_role||world_role()!=1||!replica.owner||replica.level!=map){
            roster.clear();expansion_gate.clear();shared_report={};return;
        }
        roster.update(replica.owner,replica.revision,map,replica.records);
        if(!expansion_gate.accept(replica.owner,replica.revision,map))return;
        shared_report=csce_shared::compare(replica.records,npc_local);
        const auto matches=csce_exp::matches(replica.records,npc_local);
        expanded_matched=(unsigned)matches.size();idle_count=health_count=life_count=busy_count=pose_count=0;
        for(const auto& m:matches){
            const auto& host=replica.records.at(m.host_id);
            auto* object=level.Objects.net_Find(u16(m.local_id-1));
            auto* npc=smart_cast<CCustomMonster*>(object);
            if(!npc||smart_cast<CActor*>(object)||npc->GetTmpPreDestroy()||npc->H_Parent())continue;
            const auto local=describe(*npc,map);
            if(!csce_exp::identity(local,host))continue;
            if(busy_sync&&local.alive&&host.alive){
                const bool busy=(host.detail.flags&12)!=0;
                npc->cst_set_busy(busy);
                if(busy)++busy_count;
            }
            // Managed human movement is applied only after the two-snapshot binding.
            if(native_npc&&host.kind=="npc")continue;
            const bool idle=csce_exp::idle_lease(local,host);
            if(!idle)npc->cst_release_idle();
            if(host_idle&&idle&&npc->cst_host_idle())++idle_count;
            if(native_npc&&csce_exp::eligible(local,host)&&host.alive&&local.group==host.group&&
               (idle||host.detail.speed>.15f)&&
               npc->cst_apply_pose(host.detail.yaw,host.detail.locomotion?host.detail.stance:0,
                   host.detail.locomotion?host.detail.gait:0,idle))++pose_count;
            float target=0;
            if(health_sync&&csce_exp::health_target(local,host,target)&&npc->cst_apply_health(target))++health_count;
            if(life_sync&&csce_exp::life_event(local,host)&&npc->cst_apply_life_end())++life_count;
        }
        Msg("[CSCE A-Life] matched=%u idle=%u health=%u life=%u busy=%u squads=%u",
            expanded_matched,idle_count,health_count,life_count,busy_count,(unsigned)roster.squads.size());
    }
    csce_ai_authority::SessionAuthority unified_authority;
    csce_native::Gate native_gate;
    csce_npc_binding::Confirmations npc_bindings;
    unsigned npc_pending=0,npc_unmatched=0,npc_excluded=0;
    unsigned npc_health_applied=0,npc_idle_applied=0,npc_life_applied=0;
    unsigned native_applied=0,native_matched=0,native_skipped=0;
    void reconcile_npcs(CLevel& level,CActor& actor,const char* map){
        if(!native_npc||!world_role||world_role()!=1||!replica.owner||replica.level!=map){
            if(unified_authority.clear())csce_zone::mailbox.reset();csce_spawn_profile::catalogue.clear();csce_ai_authority::revoke();npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=npc_health_applied=npc_idle_applied=npc_life_applied=0;return;
        }
        if(!native_gate.accept(replica.owner,replica.revision,map))return;
        const auto observed_at=csce_ai_authority::SessionAuthority::Clock::now();
        const auto reason=unified_authority.admission_reason(replica.owner,map,observed_at);
        const auto admission=unified_authority.accept(replica.owner,replica.revision,map,observed_at);
        if(admission==csce_ai_authority::SessionAuthority::Acceptance::Rejected)return;
        if(admission==csce_ai_authority::SessionAuthority::Acceptance::Changed){
            npc_bindings.clear();csce_spawn_profile::catalogue.clear();
            csce_zone::mailbox.reset();reset_population();
            Msg("[CSCE A-Life authority] owner=%u map=%s live_revision=%llu reason=%s",
                replica.owner,map,static_cast<unsigned long long>(replica.revision),reason);
        }
        if(entity_replication&&csce_runtime::controller().managed()&&cst_profile_verified())
            csce_spawn_profile::catalogue.update(replica.owner,replica.revision,map,replica.records);
        else csce_spawn_profile::catalogue.clear();
        // A missing, ambiguous or newly excluded NPC gets no fresh grant.
        csce_ai_authority::revoke();
        const auto confirmed=npc_bindings.update(replica.owner,replica.revision,map,replica.records,npc_local);
        const auto& matches=confirmed.confirmed;
        unsigned activity_applied=0,props_applied=0,audio_applied=0;
        auto audio_frame=[&](const csce_native::Match& match,bool scripted){
            const auto* plan=confirmed.plan(match.host_id);
            if(!plan||!plan->audio)return;
            if(!match.local_id||match.local_id>65536)return;
            const auto& remote=replica.records.at(match.host_id);
            if(remote.detail.audio.empty()||(remote.detail.audio!="-"&&audio_applied>=16))return;
            auto* object=level.Objects.net_Find(static_cast<u16>(match.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->g_Alive()||stalker->getDestroy()||stalker->H_Parent()||
                stalker->Position().distance_to_sqr(actor.Position())>1600.f)return;
            const auto local=describe(*stalker,map);
            if(!csce_npc_binding::current_instance(*plan,local,remote)||!csce_npc_binding::presentation_eligible(local,remote,scripted))return;
            const bool accepted=stalker->sound().cst_audio_grant(replica.owner,remote.detail.audio);
            if(accepted&&remote.detail.audio!="-")++audio_applied;
        };
        for(const auto& match:matches)audio_frame(match,false);
        for(const auto& match:confirmed.script_visual)audio_frame(match,true);
        for(const auto& visual:confirmed.props_visual){
            const auto* plan=confirmed.plan(visual.host_id);
            if(!plan||!plan->props)continue;
            if(props_applied>=24||!visual.local_id||visual.local_id>65536)continue;
            const auto& remote=replica.records.at(visual.host_id);
            auto* object=level.Objects.net_Find(static_cast<u16>(visual.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->cst_can_follow()||
                stalker->Position().distance_to_sqr(actor.Position())>900.f)continue;
            const auto local=describe(*stalker,map);
            if(!csce_npc_binding::current_instance(*plan,local,remote)||!csce_npc_binding::props_eligible(local,remote))continue;
            if(stalker->cst_props_grant(remote.detail.props))++props_applied;
        }
        for(const auto& visual:confirmed.script_visual){
            const auto* plan=confirmed.plan(visual.host_id);
            if(!plan||!plan->animation)continue;
            const auto& remote=replica.records.at(visual.host_id);
            if(!visual.local_id||visual.local_id>65536)continue;
            auto* object=level.Objects.net_Find(static_cast<u16>(visual.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->cst_can_follow())continue;
            const auto local=describe(*stalker,map);
            if(!csce_npc_binding::current_instance(*plan,local,remote)||!csce_npc_binding::activity_eligible(local,remote))continue;
            if(stalker->animation().cst_rest_grant(remote.detail.rest_cycle,remote.detail.rest_phase))
                ++activity_applied;
        }
        npc_pending=confirmed.pending;npc_unmatched=confirmed.unmatched;npc_excluded=confirmed.excluded;
        native_applied=0;native_matched=(unsigned)matches.size();native_skipped=0;
        npc_health_applied=npc_idle_applied=npc_life_applied=0;
        unsigned routed=0, outside=0, close=0, managed_routed=0, managed_parked=0, managed_deferred=0, rest_braked=0, rest_granted=0, rest_rejected=0, rest_waiting=0, rest_continued=0, native_transition_deferred=0;
        unsigned cst_position_count=0,cst_position_outside=0,cst_position_far=0;
        unsigned cst_position_host=0,cst_position_local=0,cst_position_mode=0;
        float cst_position_sum=0.f,cst_position_max=0.f;
        float cst_position_dx=0.f,cst_position_dy=0.f,cst_position_dz=0.f;
        for(const auto& match:matches){
            const auto& host=replica.records.at(match.host_id);
            auto* object=level.Objects.net_Find(u16(match.local_id-1));
            auto* npc=smart_cast<CCustomMonster*>(object);
            if(!npc||smart_cast<CActor*>(object)||!npc->g_Alive()||npc->GetTmpPreDestroy()||npc->H_Parent()){
                ++native_skipped;continue;
            }
            const auto here=describe(*npc,map);
            // Revalidate the actual engine object after the identity lookup.
            // No movement for story/script/dialog/animation-controlled NPCs.
            const auto* plan=confirmed.current_plan(here,host);
            if(host.kind=="npc"&&plan&&csce_npc_binding::state_eligible(here,host)){
                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){
                    if(stalker->animation().cst_native_transition_pending()){
                        ++native_transition_deferred;
                        // Existing cst_can_follow/cst_expire_follow checks
                        // yield to native ownership on the next schedule.
                        npc->cst_release_idle();
                        stalker->animation().cst_rest_revoke();
                        ++native_skipped;continue;
                    }
                }
            }
            if((host.kind=="npc"&&!plan)||!csce_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){
                ++native_skipped;continue;
            }
            if(host.kind=="npc"&&host.alive&&confirmed.name_confirmed.count(match.host_id)&&
               here.detail.display_name!=host.detail.display_name){
                if(auto* owner=smart_cast<CInventoryOwner*>(npc))
                    owner->cst_set_game_name(host.detail.display_name.c_str());
            }
            if(host.kind=="npc"&&host.alive&&confirmed.profile_confirmed.count(match.host_id)&&
               csce_detail::same_profile(here.detail.profile,host.detail.profile)&&
               (here.detail.profile.rank!=host.detail.profile.rank||here.detail.profile.reputation!=host.detail.profile.reputation)){
                if(auto* owner=smart_cast<CInventoryOwner*>(npc))
                    owner->cst_apply_rank_reputation(host.detail.profile.rank,host.detail.profile.reputation);
            }
            // Confirmations distinguish host life transitions and reject gaps.
            // Reuse existing native APIs only for this uniquely bound object.
            if(!host.alive){
                if(csce_exp::life_event(here,host)&&npc->cst_apply_life_end())++npc_life_applied;
                else ++native_skipped;
                continue;
            }
            float target_health=0.f;
            if(confirmed.health_confirmed.count(match.host_id)&&csce_exp::health_target(here,host,target_health)&&npc->cst_apply_health(target_health))++npc_health_applied;
            // Hold and route are mutually exclusive. Two distinct
            // consecutive settled host observations authorize a hold.
            if(host.kind!="npc"&&confirmed.stationary.count(match.host_id)&&csce_npc_binding::position_aligned(here,host)&&csce_exp::idle_lease(here,host)&&npc->cst_host_idle(true)){
                ++npc_idle_applied;continue;
            }
            // One native path owns human locomotion, including at the
            // old distance deadband. Protected or unavailable goals defer;
            // no forced position transform is used for ordinary humans.
            if(host.kind=="npc"){
                const auto authority=plan->mode;
                const float cst_dx=here.x-host.x,cst_dy=here.y-host.y,cst_dz=here.z-host.z;
                const float cst_error=std::sqrt(cst_dx*cst_dx+cst_dy*cst_dy+cst_dz*cst_dz);
                if(std::isfinite(cst_error)){
                    ++cst_position_count;cst_position_sum+=cst_error;
                    if(cst_error>=.25f)++cst_position_outside;
                    if(cst_error>=2.f)++cst_position_far;
                    if(cst_error>cst_position_max){
                        cst_position_max=cst_error;
                        cst_position_host=match.host_id;cst_position_local=match.local_id;
                        cst_position_mode=unsigned(authority);
                        cst_position_dx=cst_dx;cst_position_dy=cst_dy;cst_position_dz=cst_dz;
                    }
                }
                // A newly observed moving state must revoke the old rest
                // grant before the native route controller resumes.
                if(authority==csce_ai_authority::Mode::Route){
                    npc->cst_release_idle();
                    if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                        stalker->animation().cst_rest_revoke();
                }
                // A settled target must not cancel the route and restore
                // the pre-network local destination. Park at the guest's
                // current graph vertex, not a new path into the campfire.
                const bool settled=authority==csce_ai_authority::Mode::Rest&&
                    csce_npc_binding::position_aligned(here,host)&&
                    confirmed.stationary.count(match.host_id);
                if(settled&&ai().get_level_graph()){
                    Fvector at;at.set(here.x,here.y,here.z);
                    const auto& graph=ai().level_graph();
                    const auto vertex=graph.vertex_id(at);
                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,at)&&
                       npc->movement().cst_follow(vertex,&at)){
                        // A stale host walk gait is not a rest command.
                        npc->cst_apply_pose(host.detail.yaw,
                            host.detail.locomotion?host.detail.stance:0,1,true);
                        ++rest_braked;
                        if(csce_exp::idle_lease(here,host)&&npc->cst_host_idle(true,true)){
                            ++npc_idle_applied;++managed_parked;
                            if(plan&&plan->animation&&confirmed.rest_confirmed.count(match.host_id)){
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){
                                    if(stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase))
                                        ++rest_granted;
                                    else ++rest_rejected;
                                }
                            }else{
                                ++rest_waiting;
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                                    if(stalker->animation().cst_rest_continue(host.detail.rest_cycle))++rest_continued;
                            }
                        }
                        continue;
                    }
                }
                Fvector goal;goal.set(host.x,host.y,host.z);
                if((authority==csce_ai_authority::Mode::Route||authority==csce_ai_authority::Mode::Rest)&&csce_npc_binding::managed_route(here,host)&&ai().get_level_graph()&&
                    goal.distance_to_sqr(actor.Position())>2.25f){
                    const auto& graph=ai().level_graph();
                    const auto vertex=graph.vertex_id(goal);
                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,goal)&&
                        npc->movement().cst_follow(vertex,&goal)){
                        ++routed;++managed_routed;
                        const bool parked=confirmed.stationary.count(match.host_id)&&
                            csce_npc_binding::position_aligned(here,host)&&
                            csce_exp::idle_lease(here,host)&&npc->cst_host_idle(true,true);
                        if(parked){
                            ++npc_idle_applied;++managed_parked;
                            if(plan&&plan->animation){
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){
                                    if(stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase))
                                        ++rest_granted;
                                    else ++rest_rejected;
                                }
                            }else{
                                ++rest_waiting;
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                                    if(stalker->animation().cst_rest_continue(host.detail.rest_cycle))++rest_continued;
                            }
                        }
                        if(parked||host.detail.speed>.15f)
                            npc->cst_apply_pose(host.detail.yaw,
                                host.detail.locomotion?host.detail.stance:0,
                                parked?1u:(host.detail.locomotion?host.detail.gait:0),parked);
                        continue;
                    }
                }
                if(csce_npc_binding::position_aligned(here,host))++close;else ++outside;
                ++managed_deferred;continue;
            }
            csce_native::Step step;
            // Do not repeatedly override an NPC's physics during protected AI.
            if(!npc->cst_can_follow()){++native_skipped;continue;}
            if(csce_native::follow_goal(here,host)||!csce_native::step(here,host,step)){
                const float distance=csce_npc::distance(here,host);
                if(distance<.45f){++close;continue;}
                Fvector goal;goal.set(host.x,host.y,host.z);
                if(csce_native::follow_goal(here,host) && ai().get_level_graph() &&
                    goal.distance_to_sqr(actor.Position())>2.25f && npc->cst_can_follow()){
                    const auto& graph=ai().level_graph();
                    auto vertex=graph.vertex_id(goal);
                    if(graph.valid_vertex_id(vertex) && graph.inside(vertex,goal) && npc->movement().cst_follow(vertex)){
                        ++routed;continue;
                    }
                }
                ++outside;continue;
            }
            Fvector target;target.set(step.x,step.y,step.z);
            const auto& player=actor.Position();
            if(target.distance_to_sqr(player)<2.25f){
                ++native_skipped;continue;
            }
            if(npc->cst_reconcile_position(target))++native_applied;
            else ++native_skipped;
        }
        Msg("[CSCE native NPC] host=%u revision=%llu matched=%u corrected=%u skipped=%u routed=%u close=%u outside=%u human_routes=%u parked=%u deferred=%u activity_visual=%u props_visual=%u audio_visual=%u authority=host_state_machine states=%u changes=%u activated=%u retired=%u rebound=%u rest_braked=%u rest_granted=%u rest_rejected=%u rest_waiting=%u rest_continued=%u gap=%llu age_ms=%lld history_reset=%u transition_deferred=%u route_recovered=%u",
            replica.owner,(unsigned long long)replica.revision,native_matched,native_applied,native_skipped,routed,close,outside,managed_routed,managed_parked,managed_deferred,activity_applied,props_applied,audio_applied,static_cast<unsigned>(confirmed.states.size()),confirmed.state_changed,confirmed.activated,confirmed.retired,confirmed.rebound,rest_braked,rest_granted,rest_rejected,rest_waiting,rest_continued,static_cast<unsigned long long>(confirmed.revision_gap),confirmed.gap_age_ms,unsigned(confirmed.gap_history_cleared),native_transition_deferred,confirmed.route_recovered);
        static u32 cst_last_position_log=0;
        if(cst_position_count&&(!cst_last_position_log||Device.dwTimeGlobal-cst_last_position_log>=1000)){
            cst_last_position_log=Device.dwTimeGlobal;
            Msg("[CSCE NPC position summary] count=%u outside=%u far=%u mean=%.3f max=%.3f",
                cst_position_count,cst_position_outside,cst_position_far,
                cst_position_sum/float(cst_position_count),cst_position_max);
            if(cst_position_max>=.25f)
                Msg("[CSCE NPC position] host=%u local=%u error=%.3f mode=%u dx=%.3f dy=%.3f dz=%.3f",
                    cst_position_host,cst_position_local,cst_position_max,cst_position_mode,
                    cst_position_dx,cst_position_dy,cst_position_dz);
        }
    }
    static csce_adapter::Entity describe(CEntityAlive& e,const char* map) {
        const auto& p=e.Position();
        csce_adapter::Entity result{unsigned(e.ID())+1,e.human_being()?"npc":"mutant",map,"team_"+std::to_string(e.g_Team()),p.x,p.y,p.z,e.g_Alive()?1u:0u};
        auto& d=result.detail;d.present=true;
        const auto story=e.story_id();
        if(story!=ALife::_STORY_ID(-1))d.story=uint64_t(story)+1;
        auto section=e.cNameSect(),name=e.cName(),model=e.cNameVisual();
        if(section.c_str()&&csce_detail::token(section.c_str()))d.section=section.c_str();
        if(name.c_str()&&csce_detail::token(name.c_str()))d.name=name.c_str();
        if(model.c_str())d.model=csce_detail::normalize_model(model.c_str());
        const auto& direction=e.XFORM().k;
        d.yaw=std::atan2(direction.x,direction.z);
        if(!std::isfinite(d.yaw))d.yaw=0;
        d.health=normalized(e.conditions().GetHealth());
        if(auto* monster=smart_cast<CCustomMonster*>(&e)){
            d.extended=true;
            d.squad=unsigned(e.g_Squad())&255u;d.subgroup=unsigned(e.g_Group())&255u;
            if(monster->GetScriptControl())d.flags|=1;
            if(monster->animation_movement_controlled())d.flags|=2;
            if(auto* owner=smart_cast<CInventoryOwner*>(monster)){
                const char* name=owner->Name();
                if(name&&csce_detail::display_name_ok(name))d.display_name=name;
                csce_detail::Profile profile;
                const auto templ=owner->CharacterInfo().Profile(),specific=owner->cst_specific_id();
                if(templ.size()&&specific.size()){
                    const char* icon=owner->IconName();
                    const char* voice=owner->SpecificCharacter().sound_voice_prefix();
                    profile.present=true;
                    profile.template_id=templ.c_str();profile.specific_id=specific.c_str();
                    profile.icon=icon&&*icon?icon:"-";profile.voice=voice&&*voice?voice:"-";
                    profile.rank=owner->Rank();profile.reputation=owner->Reputation();profile.community=owner->Community();
                    if(csce_detail::profile_ok(profile))d.profile=std::move(profile);
                }
                if(auto* stalker=smart_cast<CAI_Stalker*>(monster)){
                    if(!d.story&&stalker->g_Alive()){
                        d.instance=stalker->cst_instance();
                        d.props=stalker->cst_props_observe();
                        d.audio=stalker->sound().cst_audio_observe();
                    }
                    if(!d.story&&stalker->g_Alive()&&csce_rest_animation::stationary(std::abs(stalker->movement().speed())))
                        d.rest_cycle=stalker->animation().cst_rest_sample(d.rest_phase);
                }
                if(owner->IsTalking())d.flags|=4;
                if(owner->IsTrading())d.flags|=8;
            }
            if(e.g_Alive()){
                d.speed=normalized(std::abs(monster->movement().speed()),100.f);
                if(auto* stalker=smart_cast<CAI_Stalker*>(monster)){
                    const auto& move=stalker->movement();
                    d.locomotion=true;
                    d.stance=move.body_state()==MonsterSpace::eBodyStateCrouch?2u:
                        move.body_state()==MonsterSpace::eBodyStateStand?1u:0u;
                    d.gait=move.movement_type()==MonsterSpace::eMovementTypeStand?1u:
                        move.movement_type()==MonsterSpace::eMovementTypeWalk?2u:
                        move.movement_type()==MonsterSpace::eMovementTypeRun?3u:0u;
                }
            }
        }
        return result;
    }
    std::map<unsigned,unsigned> npc_failed;
    std::string npc_map;
    unsigned npc_owner=0;
    void clear_npc() { npc_proxies.clear(); npc_live_profiles.clear(); npc_failed.clear(); npc_tracks.clear(); npc_map.clear(); npc_owner=0; npc_local.clear(); npc_blocked.clear(); npc_scan={}; npc_hud.clear(); native_gate.clear();if(unified_authority.clear())csce_zone::mailbox.reset();csce_spawn_profile::catalogue.clear();csce_ai_authority::revoke();npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=npc_health_applied=npc_idle_applied=npc_life_applied=0;native_applied=native_matched=native_skipped=0; expansion_gate.clear();roster.clear();shared_report={};expanded_matched=idle_count=health_count=life_count=busy_count=pose_count=0; }
    static double seconds(std::chrono::steady_clock::time_point now) {return std::chrono::duration<double>(now.time_since_epoch()).count();}
    std::chrono::steady_clock::time_point next_world{};
    Remotes remotes=nullptr; Clear clear=nullptr; unsigned outfit=0;
    std::string hud_text;
    using ZoneEnable=int(*)();
    ZoneEnable zone_enable=nullptr;
    WorldSubmit zone_submit=nullptr;
    Status zone_read=nullptr;
    bool zone_reconcile=false,entity_replication=false;
    csce_zone::Snapshot zone_view;
    std::string zone_hud;
    std::chrono::steady_clock::time_point next_zone{};
    unsigned zone_corrected=0;
    csce_population::Report population_report;
    csce_population::History population_history;
    std::chrono::steady_clock::time_point population_at{},population_log_at{};
    unsigned population_owner=0;
    std::string population_scope;
    void reset_population(){population_history.clear();population_report={};population_at={};population_log_at={};population_owner=0;population_scope.clear();}
    void reset_zone_view(){reset_population();csce_zone::mailbox.reset();zone_view={};zone_hud.clear();next_zone={};zone_corrected=0;}
    void zone_console(const char* args){
        if(!zone_view.owner){Msg("[CSCE Zone] Waiting for host ALife census");return;}
        const auto& c=zone_view.census;
        const std::string cmd=args?args:"";
        if(cmd=="help"){Msg("[CSCE Zone] cst_zone list | squads | sites | entities | help");return;}
        Msg("[CSCE Zone] host=%u total=%u details=%u complete=%u areas_complete=%u corrected=%u",
            zone_view.owner,c.total,(unsigned)c.rows.size(),c.complete?1u:0u,c.areas_complete?1u:0u,zone_corrected);
        if(cmd=="squads"||cmd=="entities"){
            for(const auto& r:c.rows){
                if(cmd=="squads"&&r.kind!="squad")continue;
                Msg("[CSCE Zone] %s %s map=%s team=%u squad=%s site=%s online=%u alive=%u members=%u",
                    r.kind.c_str(),r.name.c_str(),r.level.c_str(),r.team,r.squad.c_str(),r.site.c_str(),r.online,r.alive,r.members);
            }
        }else if(cmd=="sites"){
            std::map<std::string,std::map<unsigned,unsigned>> sites;
            for(const auto& r:c.rows)if(r.kind!="squad"&&r.alive&&r.site!="-"&&r.site!="unknown")++sites[r.level+"/"+r.site][r.team];
            for(const auto& row:sites)for(const auto& team:row.second)Msg("[CSCE Zone] site=%s team=%u observed=%u",row.first.c_str(),team.first,team.second);
            Msg("[CSCE Zone] Site assignment sample, not faction ownership");
        }else{
            for(const auto& a:c.areas)Msg("[CSCE Zone] %s team=%u live=%u online=%u offline=%u dead=%u squads=%u",
                a.level.c_str(),a.team,a.live,a.online,a.live-a.online,a.dead,a.groups);
        }
    }
    void zone_frame(const char* map,std::chrono::steady_clock::time_point now){
        if(!zone_enable||!zone_read||!zone_submit||!world_role||now<next_zone)return;
        next_zone=now+std::chrono::milliseconds(750);
        csce_engine_opt::Measure measure(perf_zone);
        const int role=world_role();
        if(!role||!zone_enable()){reset_zone_view();next_zone=now+std::chrono::milliseconds(750);return;}
        auto& buf=zone_scratch.get(csce_zone::capacity);
        csce_zone::Snapshot snapshot;
        if(zone_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!csce_zone::parse(buf.data(),snapshot))snapshot={};
        const auto pending=csce_zone::mailbox.get();
        zone_corrected=pending.second;
        if(role==2&&!pending.first.empty())zone_submit(pending.first.c_str());
        const bool unified_offline=role==1&&native_npc&&zone_reconcile&&
            csce_runtime::controller().managed()&&cst_profile_verified()&&
            unified_authority.allows_offline(snapshot.owner,snapshot.census.scope,
                csce_ai_authority::SessionAuthority::Clock::now())&&
            snapshot.census.scope==map;
        csce_zone::mailbox.configure(role,map,unified_offline,snapshot,
            unified_offline&&entity_replication,unified_authority.deadline());
        if(!snapshot.owner){reset_population();zone_view={};zone_hud=" | Zone: waiting";return;}
        unsigned live=0,online=0,squads=0;
        for(const auto& a:snapshot.census.areas){live+=a.live;online+=a.online;squads+=a.groups;}
        zone_hud=" | Zone "+std::to_string(snapshot.census.rows.size())+"/"+std::to_string(snapshot.census.total)+" registry";
        zone_hud+=" | "+std::to_string(live-online)+" offline / "+std::to_string(squads)+" squads";
        if(!snapshot.census.complete)zone_hud+=" partial";
        if(!snapshot.census.areas_complete)zone_hud+=" partial";
        zone_hud+=" | shared A-Life "+std::to_string(online)+" online";
        unsigned sampled_groups=0;
        uint64_t declared_members=0;
        for(const auto& r:snapshot.census.rows)if(r.kind=="squad"){++sampled_groups;declared_members+=r.members;}
        zone_hud+=" | roster "+std::to_string(sampled_groups)+" groups / "+std::to_string(declared_members)+" declared";
        if(!snapshot.census.complete)zone_hud+=" (sampled)";
        if(zone_reconcile){
            zone_hud+=" | corrected "+std::to_string(zone_corrected);
            const auto report=csce_zone::mailbox.report();
            if(!report.empty())zone_hud+=" | "+report;
        }
        if(role==1){
            if(population_owner!=snapshot.owner||population_scope!=map||
               snapshot.census.scope!=map||
               now-population_at>std::chrono::seconds(3))reset_population();
            if(!pending.first.empty()){
                csce_zone::Census local;std::string verb;
                std::istringstream input(pending.first);
                if(input>>verb&&verb=="ZONEPUT"&&csce_zone::read(input,local)&&local.scope==map){
                    population_report=population_history.update(local,snapshot,now);
                    if(population_report.ready&&(population_report.stable_missing||population_report.stable_extra||
                        population_report.stable_displaced)&&
                        (population_log_at==std::chrono::steady_clock::time_point{}||
                            now-population_log_at>=std::chrono::milliseconds(1500))){
                        population_log_at=now;
                        Msg("[CSCE NPC population] stable missing=%u extra=%u displaced=%u other_map_host=%u other_map_guest=%u",
                            population_report.stable_missing,population_report.stable_extra,population_report.stable_displaced,
                            population_report.host_here_guest_elsewhere,population_report.guest_here_host_elsewhere);
                    }
                    population_at=now;population_owner=snapshot.owner;population_scope=map;
                }else reset_population();
            }
            zone_hud+=csce_population::hud(population_report);
        }else reset_population();
        zone_view=std::move(snapshot);
    }
    WorldSubmit story_submit=nullptr,story_mark=nullptr;
    Status story_read=nullptr,story_status=nullptr;
    using QuestRead=int (*)(char*,unsigned,uint64_t*);
    QuestRead story_fresh_read=nullptr;
    csce_story::Snapshot story_view;
    std::chrono::steady_clock::time_point next_story{};
    std::string story_hud;
    uint64_t story_revision=0,story_event_cursor=0;
    unsigned story_seen_host=0;
    bool story_follow=true,story_event_baseline=false;
    std::string story_focus_stamp;
    csce_story::Journal story_local;
    csce_quest::ScanGate quest_scan_gate;
    std::chrono::steady_clock::time_point quest_last_scan{};
    std::string quest_notice="Shared quests: waiting";
    void quest_progress_console(){
        if(!story_read||!world_role||!world_role()){
            Msg("[CSCE quest] No current session");return;
        }
        std::vector<char> buf(csce_story::capacity);
        csce_story::Snapshot v;
        if(story_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!csce_story::parse(buf.data(),v)){
            Msg("[CSCE quest] Waiting for a fresh server journal");return;
        }
        const auto report=csce_quest::summarize(v);
        if(!report.available){Msg("[CSCE quest] Host journal unavailable");return;}
        Msg("[CSCE quest] Main quests: host completed=%u active=%u failed=%u unknown=%u; team matched completion=%u; journal=%s",
            report.completed,report.active,report.failed,report.unknown,report.shared_completed,
            report.host_complete?"complete":"partial");
        for(const auto& row:report.rows)
            Msg("[CSCE quest] %s state=%c matched=%u/%u different=%u unavailable=%u",
                row.id.c_str(),row.state,row.matched,report.total,row.different,row.unavailable);
    }
    void reset_story_view(){
        csce_quest_execution::gate.clear();
        quest_scan_gate.reset();quest_last_scan={};quest_notice="Shared quests: waiting";
        story_view={};story_local={};story_hud.clear();next_story={};story_revision=0;
        story_event_cursor=0;story_seen_host=0;story_event_baseline=false;story_focus_stamp.clear();
    }
    void story_compare_console(){
        auto h=story_view.members.find(story_view.host);
        if(h==story_view.members.end()||story_local.map.empty()){
            Msg("[CSCE story] Waiting for a fresh local and host journal");return;
        }
        const auto report=csce_campaign_sync::compare(h->second.journal,story_local);
        Msg("[CSCE story] matched tasks=%u objectives=%u/%u full=%d map=%d selection=%d",
            report.tasks_matched,report.objectives_matched,report.objectives_total,report.complete?1:0,
            report.same_map?1:0,report.selection?1:0);
        Msg("[CSCE story] missing=%u extra=%u shape=%u objectives=%u unknown=%u",
            report.missing,report.extra,report.shape,report.objective,report.unknown);
        for(const auto& d:report.details)
            Msg("[CSCE story] %s: %s goal=%u host=%c local=%c",d.task.c_str(),
                csce_campaign_sync::label(d.kind),d.objective,d.host,d.guest);
        if(!report.aligned())
            Msg("[CSCE story] Complete local prerequisites or use a trusted host campaign checkpoint. No forced completion.");
    }
    void story_events(const csce_story::Snapshot& v){
        if(!story_event_baseline||story_seen_host!=v.host||
           (!v.events.empty()&&v.events.back().seq<story_event_cursor)){
            story_seen_host=v.host;story_event_baseline=true;
            story_event_cursor=v.events.empty()?0:v.events.back().seq;
            story_focus_stamp.clear();return;
        }
        if(!v.events.empty()&&v.events.front().seq>story_event_cursor&&v.events.front().seq-story_event_cursor>1)
            Msg("[CSCE campaign] Event history gap; use current journal comparison, not old event replay.");
        for(const auto& e:v.events){
            if(e.seq<=story_event_cursor)continue;
            if(e.kind=="new"||e.kind=="objective"||e.kind=="removed"||e.kind=="active"||e.kind=="flag_on"||e.kind=="flag_off")
                Msg("[CSCE campaign event] %s %s %s -> %s",e.kind.c_str(),e.task.c_str(),e.before.c_str(),e.after.c_str());
            story_event_cursor=e.seq;
        }
    }
    void story_apply_focus(CLevel& level,const csce_story::Journal& local,const csce_story::Journal& host){
        if(!story_follow||!world_role||world_role()!=1||Device.Paused())return;
        auto* actor=smart_cast<CActor*>(level.CurrentEntity());
        if(!actor||!actor->g_Alive()||level.CurrentControlEntity()!=actor||
           actor->IsTalking()||actor->IsTrading())return;
        const auto it=host.tasks.find(host.active);
        if(it==host.tasks.end()){story_focus_stamp.clear();return;}
        const std::string stamp=host.map+"|"+host.active+"|"+std::to_string(it->second.active)+"|"+it->second.goals;
        if(story_focus_stamp==stamp)return;
        if(csce_story::aligned(host,local)){story_focus_stamp=stamp;return;}
        csce_campaign_sync::Focus focus;
        if(!csce_campaign_sync::focus(host,local,focus))return;
        // Revalidate the actual engine task immediately before selecting it.
        // SetActiveTask changes native PDA tracking only; no task callbacks,
        // reward grants, info-portions, or task completion are invoked.
        auto& manager=level.GameTaskManager();
        CGameTask* target=nullptr;
        unsigned found=0;
        for(const auto& row:manager.GetGameTasks())
            if(row.task_id.c_str()&&focus.task==row.task_id.c_str()){
                ++found;target=row.game_task;
            }
        if(found!=1||!target||target->GetTaskType()!=eTaskTypeStoryline||
           target->GetTaskState()!=eTaskStateInProgress||
           target->GetObjectivesCount()!=it->second.goals.size()||
           focus.objective>=target->GetObjectivesCount())return;
        for(unsigned n=0;n<it->second.goals.size();++n)
            if(unsigned(target->ObjectiveState((TASK_OBJECTIVE_ID)n))!=unsigned(it->second.goals[n]-'0'))return;
        manager.SetActiveTask(target,(TASK_OBJECTIVE_ID)focus.objective);
        story_focus_stamp=stamp;
        Msg("[CSCE story] Native PDA now tracks %s objective %u",focus.task.c_str(),focus.objective);
    }
    void story_console(const char* args) {
        const std::string cmd=args?args:"";
        if(cmd=="execution on"||cmd=="execution off"){
            csce_quest_execution::gate.enable(cmd=="execution on");
            Msg("[CSCE quest] Native completion coordination %s (experimental, guest only)",
                csce_quest_execution::gate.enabled()?"enabled":"disabled");
            return;
        }
        if(cmd=="progress"){quest_progress_console();return;}
        if(cmd=="compare"){story_compare_console();return;}
        if(cmd=="follow"||cmd=="follow on"){
            story_follow=true;story_focus_stamp.clear();Msg("[CSCE story] Follow host PDA enabled");return;
        }
        if(cmd=="follow off"){story_follow=false;Msg("[CSCE story] Follow host PDA disabled");return;}
        if(cmd=="shared status"||cmd=="shared player"||cmd=="shared history"||cmd.rfind("shared save ",0)==0){
            if(!world_role||!world_role()||!story_mark||!story_view.host){
                Msg("[CSCE shared saves] No current session journal");return;
            }
            std::string request;
            if(cmd=="shared status")request="SHAREDSAVESTATUS";
            else if(cmd=="shared player")request="SHAREDPLAYER";
            else if(cmd=="shared history")request="SHAREDSAVEHISTORY";
            else {
                if(world_role()!=2){Msg("[CSCE shared saves] Host only");return;}
                std::istringstream in(cmd.substr(12));uint64_t rev=0;
                if(!(in>>rev)||!rev||!csce_story::end(in)){
                    Msg("[CSCE shared saves] Usage: cst_story shared save <revision>");return;
                }
                request="SHAREDSAVE "+std::to_string(story_view.revision)+" "+std::to_string(rev);
            }
            Msg(story_mark(request.c_str())?"[CSCE shared saves] Request queued":"[CSCE shared saves] Request pending or disconnected");
            return;
        }
        if(cmd=="character status"||cmd.rfind("character save ",0)==0){
            if(!world_role||!world_role()||!story_mark){
                Msg("[CSCE character] No current session");return;
            }
            const auto request=cmd=="character status"?std::string("CHARSTATUS"):"CHARSAVE "+cmd.substr(15);
            Msg(story_mark(request.c_str())?"[CSCE character] Request queued":"[CSCE character] Invalid request, pending or disconnected");
            return;
        }
        if(cmd=="sync"||cmd.rfind("ack ",0)==0){
            if(!world_role||!world_role()||!story_mark){
                Msg("[CSCE story] No current session journal");return;
            }
            const auto request=cmd=="sync"?std::string("CAMPAIGNSYNC"):"CAMPAIGNACK "+cmd.substr(4);
            Msg(story_mark(request.c_str())?"[CSCE story] Campaign sync request queued":"[CSCE story] Invalid request, pending or disconnected");
            return;
        }
        if(cmd=="recovery"||cmd.rfind("anchor ",0)==0){
            if(!world_role||!world_role()||!story_mark||!story_view.host){
                Msg("[CSCE story] No current session journal");return;
            }
            std::string request="CAMPAIGNRECOVERY";
            if(cmd!="recovery"){
                if(world_role()!=2){Msg("[CSCE story] Only the host can anchor a checkpoint");return;}
                std::istringstream in(cmd.substr(7));uint64_t rev=0;
                if(!(in>>rev)||!rev||!csce_story::end(in)){
                    Msg("[CSCE story] Usage: cst_story anchor <checkpoint_revision>");return;
                }
                request="CAMPAIGNANCHOR "+std::to_string(story_view.revision)+" "+std::to_string(rev);
            }
            Msg(story_mark(request.c_str())?"[CSCE story] Campaign request queued":"[CSCE story] Request pending or disconnected");
            return;
        }
        if(cmd=="ready"||cmd=="unready"){
            if(!story_view.host||!story_mark){Msg("[CSCE story] No current session journal");return;}
            const auto request="STORYFULLREADY "+std::to_string(story_view.revision)+(cmd=="ready"?" 1":" 0");
            Msg(story_mark(request.c_str())?"[CSCE story] Readiness requested":"[CSCE story] Request pending or disconnected");
            return;
        }
        if(cmd=="help"){Msg("[CSCE story] list | compare | progress | execution on | execution off | follow on | follow off | ready | unready | anchor <revision> | recovery | shared save <revision> | shared status | shared player | shared history | sync | ack <epoch> <revision> | character status | character save <revision> | help. No automatic quest completion.");return;}
        if(!story_view.host){Msg("[CSCE story] Waiting for host journal");return;}
        Msg("[CSCE story] host=%u revision=%llu players=%u",story_view.host,(unsigned long long)story_view.revision,story_view.total);
        auto h=story_view.members.find(story_view.host);
        for(const auto& row:story_view.members){
            const auto& j=row.second.journal;
            Msg("[CSCE story] player=%u map=%s active=%s ready=%u complete=%u",row.first,j.map.c_str(),j.active.c_str(),row.second.ready?1u:0u,j.complete?1u:0u);
            for(const auto& task:j.tasks){
                Msg("[CSCE story]   %s type=%u active_goal=%u goals=%s",task.first.c_str(),task.second.type,task.second.active,task.second.goals.c_str());
            }
            if(h!=story_view.members.end())Msg("[CSCE story] active quest aligned=%u",csce_story::aligned(h->second.journal,j)?1u:0u);
        }
        for(const auto& e:story_view.events)Msg("[CSCE story] #%llu %s %s %s -> %s",(unsigned long long)e.seq,e.kind.c_str(),e.task.c_str(),e.before.c_str(),e.after.c_str());
    }
    void story_frame(CLevel& level,const char* map,std::chrono::steady_clock::time_point now){
        if(!story_submit||!story_read||!story_status||!world_role)return;
        const auto quest_generation=::cst_quest_generation();
        if(now<next_story&&(!quest_scan_gate.dirty(quest_generation)||
            now-quest_last_scan<std::chrono::milliseconds(250)))return;
        quest_last_scan=now;
        next_story=now+std::chrono::milliseconds(750);
        csce_engine_opt::Measure measure(perf_story);
        if(!world_role()){reset_story_view();story_hud=" | story: waiting";return;}
        char status_buf[256]{};
        if(story_status(status_buf,sizeof(status_buf))>0)Msg("[CSCE story] %s",status_buf);
        csce_story::Journal j;j.map=map;j.complete=true;
        const auto& registry=level.GameTaskManager().GetGameTasks();
        auto* active=level.GameTaskManager().ActiveTask(eTaskTypeStoryline);
        unsigned objectives=0;
        auto add_task=[&](const char* key,CGameTask* task){
            if(!key||!task||!csce_story::token(key)||j.tasks.count(key)){j.complete=false;return;}
            csce_story::Task t;
            t.type=(unsigned)task->GetTaskType();
            const auto n=(unsigned)task->GetObjectivesCount();
            t.active=(unsigned)task->ActiveObjectiveIdx();
            if(t.type>2||!n||t.active>=n||j.tasks.size()>=csce_story::task_limit||n>csce_story::objective_limit-objectives){j.complete=false;return;}
            for(unsigned k=0;k<n;++k){
                const auto state=(unsigned)task->ObjectiveState((TASK_OBJECTIVE_ID)k);
                t.goals.push_back(state<=2?char('0'+state):'x');
            }
            objectives+=n;j.tasks.emplace(key,std::move(t));
        };
        // Include active main quest first, then other in-progress tasks, then history.
        if(active){
            for(const auto& row:registry)if(row.game_task==active){
                add_task(row.task_id.c_str(),active);
                auto i=j.tasks.find(row.task_id.c_str()?row.task_id.c_str():"");
                if(i!=j.tasks.end()&&i->second.type==0&&i->second.goals[0]=='1')j.active=i->first;
                break;
            }
        }
        for(unsigned pass=0;pass<2;++pass)for(const auto& row:registry){
            if(!row.game_task){j.complete=false;continue;}
            if(row.game_task==active)continue;
            const bool progress=row.game_task->GetTaskState()==eTaskStateInProgress;
            if(progress!=(pass==0))continue;
            add_task(row.task_id.c_str(),row.game_task);
        }
        // Read a native ALife info registry only for the current actor.
        // objects_ptr does not create missing entries in the ALife registry.
        auto* info_actor=smart_cast<CActor*>(level.CurrentEntity());
        if(info_actor&&level.CurrentControlEntity()==info_actor&&ai().get_alife()&&info_actor->m_known_info_registry){
            const auto* flags=info_actor->m_known_info_registry->registry().objects_ptr(info_actor->ID());
            if(flags){
                j.flags_observed=j.flags_complete=true;
                for(const auto& item:*flags){
                    const char* flag=item.info_id.c_str();
                    if(!flag||!csce_story::token(flag)||std::string(flag)=="-"){
                        j.flags_complete=false;continue;
                    }
                    if(j.flags.count(flag))continue;
                    if(j.flags.size()>=csce_story::Journal::flag_limit){
                        j.flags_complete=false;continue;
                    }
                    j.flags.insert(flag);
                }
            }
        }
        story_local=j;const auto scan=csce_story::scan(j);
        if(!scan.empty()&&story_submit(scan.c_str()))quest_scan_gate.consumed(quest_generation);
        csce_campaign_gate::Report campaign;
        campaign_report(campaign);
        csce_lobby::View lobby; lobby_report(lobby);
        auto& buf=story_scratch.get(csce_story::capacity);
        csce_story::Snapshot v;
        uint64_t quest_sample=0;
        const auto capacity=static_cast<unsigned>(buf.size());
        int read_result=story_fresh_read?
            story_fresh_read(buf.data(),capacity,&quest_sample):0;
        if(read_result<=0){
            quest_sample=0;
            read_result=story_read(buf.data(),capacity);
        }
        if(read_result<=0||!csce_story::parse(buf.data(),v)||!v.host){
            csce_quest_execution::gate.clear();story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";quest_notice="Shared quests: waiting";return;
        }
        auto h=v.members.find(v.host);
        unsigned ready=0,aligned=0;
        story_events(v);
        for(const auto& row:v.members){
            const bool full=h!=v.members.end()&&csce_story::full_aligned(h->second.journal,row.second.journal);
            if(full)++aligned;
            if(full&&row.second.ready)++ready;
        }
        story_hud=" | Story "+std::to_string(aligned)+"/"+std::to_string(v.total)+" matched, "+std::to_string(ready)+" ready";
        if(h!=v.members.end()){
            const auto report=csce_campaign_sync::compare(h->second.journal,j);
            story_hud+=" | Goals "+std::to_string(report.objectives_matched)+"/"+std::to_string(report.objectives_total);
            if(!report.complete)story_hud+=" partial";
            if(!report.same_map)story_hud+=" different map";
            if(report.missing||report.extra||report.shape||report.objective||report.unknown)
                story_hud+=" | Story differs";
            const auto flags=csce_story::compare_flags(h->second.journal,j);
            if(!flags.available)story_hud+=" | Script flags unavailable";
            else{
                story_hud+=" | Script flags matched "+std::to_string(flags.matched)+
                    " H/G only "+std::to_string(flags.host_only)+"/"+std::to_string(flags.guest_only);
                if(!flags.complete)story_hud+=" (partial)";
            }
            story_hud+=" | "+csce_quest::differences_notice(csce_quest::differences(h->second.journal,j));
            story_apply_focus(level,j,h->second.journal);
        }
        if(story_revision!=v.revision){
            story_revision=v.revision;
            Msg("[CSCE story] active=%s aligned=%u/%u ready=%u",h==v.members.end()?"-":h->second.journal.active.c_str(),aligned,v.total,ready);
        }
        if(campaign.guard)story_hud+=" | Campaign "+std::to_string(campaign.ready())+"/"+std::to_string(campaign.rows.size());
        const auto progress=csce_quest::summarize(v);
        quest_notice=progress.available?
            "Main quests: "+std::to_string(progress.shared_completed)+"/"+std::to_string(progress.completed)+" shared completions":
            "Shared quests: waiting";
        if(progress.available&&!progress.host_complete)quest_notice+=" (partial)";
        const auto side_progress=csce_quest::summarize(v,1);
        if(side_progress.available)quest_notice+=" | Side quests: "+std::to_string(side_progress.shared_completed)+"/"+std::to_string(side_progress.completed)+" shared completions";
        quest_notice+=" | "+csce_quest::campaign_notice(csce_quest::campaign(v));
        if(world_role&&world_role()==1)
            {if(quest_sample)csce_quest_execution::gate.publish_host(v,map,now);
            else csce_quest_execution::gate.retain_cached(v,map);}
        else csce_quest_execution::gate.clear();
        if(csce_quest_execution::gate.enabled()&&world_role&&world_role()==1)
            story_hud+=" | Shared quest execution ON";
        if(world_role&&world_role()==1){
            static csce_story::Clock::time_point cst_quest_log_at{};
            if(now-cst_quest_log_at>=std::chrono::seconds(8)){
                cst_quest_log_at=now;
                Msg("[CSCE quest evidence] status=%s sample=%llu",csce_quest_execution::gate.evidence(now),
                    static_cast<unsigned long long>(quest_sample));
                Msg("[CSCE quest compare] %s",quest_notice.c_str());
                const auto cst_host_tasks=v.members.find(v.host);
                if(cst_host_tasks!=v.members.end()){
                    const auto& remote=cst_host_tasks->second.journal;
                    for(const auto& line:csce_quest::task_diagnostics(remote,j))
                        Msg("[CSCE quest divergence] %s",line.c_str());
                }
            }
        }
        story_view=std::move(v);
    }
    using InterEnable=int(*)();
    InterEnable inter_enable=nullptr;
    WorldSubmit inter_submit=nullptr;
    Status inter_read=nullptr;
    bool interactions_enabled=false,doors_enabled=false;
    std::chrono::steady_clock::time_point next_interaction{};
    csce_inter::Snapshot inter_view;
    csce_inter::DoorConfirmations door_confirmations;
    std::string inter_hud;
    uint64_t last_inter_revision=0;
    void reset_interactions(){reset_dynamic_view();door_confirmations.clear();inter_view={};inter_hud.clear();last_inter_revision=0;next_interaction={};}
    void interaction_command(const char*){
        if(!interactions_enabled||!inter_view.host){Msg("[CSCE interactions] No current host snapshot. Enable interaction telemetry and load same map.");return;}
        Msg("[CSCE interactions] map=%s objects=%u",inter_view.map.c_str(),(unsigned)inter_view.objects.size());
        for(const auto& row:inter_view.objects)
            Msg("[CSCE interactions] %s %s state=%u count=%u phase=%.2f/%.2f",row.kind.c_str(),row.name.c_str(),row.state,row.count,row.phase,row.duration);
    }
    bool describe_interaction(IGameObject* object,csce_inter::Object& row){
        auto* game=smart_cast<CGameObject*>(object);
        if(!game||game->H_Parent()||game->GetTmpPreDestroy()||game->ID()==u16(-1))return false;
        auto section=game->cNameSect(),name=game->cName();
        if(!section.c_str()||!name.c_str()||!csce_inter::token(section.c_str())||!csce_inter::token(name.c_str()))return false;
        row.id=unsigned(game->ID())+1;row.section=section.c_str();row.name=name.c_str();
        auto story=game->story_id();if(story!=ALife::_STORY_ID(-1))row.story=uint64_t(story)+1;
        const auto& p=game->Position();row.x=p.x;row.y=p.y;row.z=p.z;
        if(auto* box=smart_cast<CInventoryBox*>(object)){
            row.kind="box";row.state=(box->closed()?1u:0u)|(box->can_take()?2u:0u)|(box->in_use()?4u:0u);row.count=(unsigned)box->m_items.size();
        }else if(auto* zone=smart_cast<CCustomZone*>(object)){
            row.kind="zone";row.state=(unsigned)zone->ZoneState();
        }else if(auto* physics=smart_cast<CPhysicObject*>(object)){
            auto visual=game->cNameVisual();std::string key=row.name+" "+row.section+" "+(visual.c_str()?visual.c_str():"");
            for(char& c:key)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
            if(key.find("door")==std::string::npos)return false;
            bool playing=false;
            if(!physics->cst_door_pose(row.phase,row.duration,playing))return false;
            row.kind="door";row.state=playing?1u:0u;
        }else return false;
        return csce_inter::valid(row);
    }
#include "csce_dynamic_world_hook.inc"
    void interactions_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
        if(!interactions_enabled||!inter_enable||!inter_submit||!inter_read||!world_role||now<next_interaction)return;
        next_interaction=now+std::chrono::milliseconds(750);
        const int role=world_role();
        if(!role||!inter_enable()){reset_interactions();next_interaction=now+std::chrono::milliseconds(750);return;}
        struct Entry{csce_inter::Object row;IGameObject* object;float distance;};
        std::vector<Entry> local;
        for(u32 i=0;i<level.Objects.o_count();++i){
            auto* object=level.Objects.o_get_by_iterator(i);
            if(!object)continue;
            const auto distance=object->Position().distance_to_sqr(actor.Position());
            if(!std::isfinite(distance)||distance>90.f*90.f)continue;
            csce_inter::Object row;
            if(describe_interaction(object,row))local.push_back({std::move(row),object,distance});
        }
        if(role==2){
            std::sort(local.begin(),local.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
            if(local.size()>csce_inter::limit)local.resize(csce_inter::limit);
            std::vector<csce_inter::Object> rows;for(auto& x:local)rows.push_back(x.row);
            const auto scan=csce_inter::scan(map,rows);if(!scan.empty())inter_submit(scan.c_str());
        }
        char buffer[16384]{};
        csce_inter::Snapshot snapshot;
        if(inter_read(buffer,sizeof(buffer))<=0||!csce_inter::parse(buffer,snapshot)||!snapshot.host||snapshot.map!=map){
            door_confirmations.clear();inter_view={};inter_hud=" | objects: waiting";return;
        }
        if(role!=1||!doors_enabled||dynamic_read)door_confirmations.clear();
        const bool door_sample=role==1&&doors_enabled&&!dynamic_read&&
            door_confirmations.observe(snapshot,map,now);
        unsigned matched=0,different=0,applied=0;
        if(role==1)for(const auto& host:snapshot.objects){
            Entry* candidate=nullptr;unsigned n=0,remote_n=0;
            for(auto& x:local)if(csce_inter::same_identity(x.row,host)){candidate=&x;++n;}
            for(const auto& other:snapshot.objects)if(csce_inter::same_identity(other,host))++remote_n;
            if(n!=1||remote_n!=1)continue;
            ++matched;const auto& here=candidate->row;
            if(here.state!=host.state||here.count!=host.count||std::abs(here.phase-host.phase)>.05f)++different;
            if(door_sample&&door_confirmations.allows(here,host)){
                if(auto* door=smart_cast<CPhysicObject*>(candidate->object)){
                    csce_inter::Object live;
                    if(!door->getDestroy()&&level.Objects.net_Find(door->ID())==candidate->object&&
                       describe_interaction(candidate->object,live)&&
                       live.id==here.id&&door_confirmations.consume(live,host,now)){
                        door->anim_time_set(host.phase);++applied;
                    }
                }
            }
        }
        inter_hud=" | objects: "+std::to_string(snapshot.objects.size());
        if(role==1)inter_hud+=" / "+std::to_string(matched)+" matched";
        if(last_inter_revision!=snapshot.revision){
            last_inter_revision=snapshot.revision;
            Msg("[CSCE interactions] objects=%u matched=%u different=%u door_pose_applied=%u",(unsigned)snapshot.objects.size(),matched,different,applied);
        }
        inter_view=std::move(snapshot);
    }
    WorldSubmit inv_request=nullptr,inv_scan_submit=nullptr;
    Status inv_reply=nullptr;
    bool inv_enabled=false;
    std::chrono::steady_clock::time_point next_inv_scan{};
#include "csce_native_stash_hook.inc"
#include "csce_give_native.inc"
    void inventory_command(const char* args) {
        if(stash_busy()){Msg("[CSCE inventory] Native stash transfer pending");return;}
        if(!inv_enabled||!inv_request){Msg("[CSCE inventory] Start an INVENTORY test profile and load a level first.");return;}
        std::string command=args?args:"";
        if(command.empty()||command=="help"){
            Msg("[CSCE inventory] Experimental cache ONLY; does not change native inventory.");
            Msg("[CSCE inventory] list | ground | <revision> take <item> <count> | <revision> put <item> <count>");
            Msg("[CSCE inventory] <revision> offer <player_id> <item> <count> <test_credits> | <revision> accept <offer_id> | <revision> cancel <offer_id>");
            return;
        }
        if(command=="list")command="INVREAD";
        else if(command=="ground")command="INVGROUND";
        else {
            if(command.size()>240||command.find_first_of("\r\n|")!=std::string::npos||
               command.empty()||command[0]<'0'||command[0]>'9'){Msg("[CSCE inventory] Invalid command; use cst_inventory help");return;}
            command="INVDO "+command;
        }
        Msg(inv_request(command.c_str())?"[CSCE inventory] Request queued":"[CSCE inventory] Not connected or previous request pending; use list again");
    }
    void inventory_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!inv_enabled||!inv_reply)return;
        char reply[8192]{};
        if(inv_reply(reply,sizeof(reply))>0&&!stash_reply(level,actor,map,reply)) {
            // Print each bounded row separately to keep the console readable.
            std::istringstream input(reply);std::string row;
            while(std::getline(input,row,'|'))Msg("[CSCE inventory] %s",row.c_str());
        }
        stash_frame(level,actor,map,now);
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
            if(!section.c_str()||!csce_sync::token(section.c_str()))continue;
            rows.push_back({unsigned(object->ID())+1,section.c_str(),p,normalized(item->GetCondition()),d});
        }
        std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});
        if(rows.size()>32)rows.resize(32);
        std::ostringstream scan;scan.imbue(std::locale::classic());
        scan<<"INVSCAN "<<map<<' '<<rows.size();
        for(const auto& row:rows)scan<<' '<<row.id<<' '<<row.section<<' '<<row.pos.x<<' '<<row.pos.y<<' '<<row.pos.z<<' '<<row.condition;
        inv_scan_submit(scan.str().c_str());
    }
    WorldSubmit coop_submit=nullptr;
    Status coop_read=nullptr;
    std::chrono::steady_clock::time_point next_coop{};
    std::string coop_hud;
    uint64_t coop_revision=0;
    csce_environment::ClockGate environment_gate;
    bool clock_sync=false, weather_sync=false;
    void reset_session() {environment_gate.clear();stash_reset();reset_party_view();coop_hud.clear();coop_revision=0;next_coop={};}
    static float normalized(float x,float upper=1.f) {return std::isfinite(x)?std::max(0.f,std::min(upper,x)):0.f;}
    void session_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!coop_submit||!coop_read||!world_role||!g_pGamePersistent||now<next_coop)return;
        next_coop=now+std::chrono::milliseconds(500);
        const int role=world_role();
        if(!role){environment_gate.clear();coop_hud=" | sync: waiting";return;}
        csce_sync::Player p;
        p.map=map;
        auto& condition=actor.conditions();
        p.health=normalized(condition.GetHealth());
        p.power=normalized(condition.GetPower());
        p.radiation=normalized(condition.GetRadiation());
        p.money=actor.get_money();
        const auto& inventory=actor.inventory();
        p.count=static_cast<unsigned>(inventory.m_all.size());
        p.weight=normalized(inventory.TotalWeight(),100000.f);
        p.complete=1;
        for(auto* item:inventory.m_all) {
            if(!item){p.complete=0;break;}
            const auto* section=item->object().cNameSect().c_str();
            if(!section||!csce_sync::token(section)){p.complete=0;break;}
            ++p.items[section];
            if(p.items.size()>csce_sync::item_limit){p.complete=0;break;}
        }
        if(!p.complete)p.items.clear();
        // Inspect the actual task registry, never call task completion or Lua callbacks.
        const auto& tasks=level.GameTaskManager().GetGameTasks();
        p.task_count=static_cast<unsigned>(tasks.size());p.tasks_complete=1;
        for(const auto& task:tasks){
            const auto* key=task.task_id.c_str();
            if(!key||!task.game_task||!csce_sync::token(key)){p.tasks_complete=0;break;}
            const auto state=static_cast<unsigned>(task.game_task->GetTaskState());
            if(state>8||!p.tasks.emplace(key,state).second||p.tasks.size()>csce_sync::task_limit){p.tasks_complete=0;break;}
        }
        if(!p.tasks_complete)p.tasks.clear();
        auto& environment=g_pGamePersistent->Environment();
        csce_sync::Environment e;
        e.map=map;e.time=level.GetEnvironmentGameTime();e.factor=level.GetEnvironmentTimeFactor();
        auto weather=environment.GetWeather();
        e.weather=weather.c_str()&&csce_sync::token(weather.c_str())?weather.c_str():"unknown";
        e.fx=environment.IsWFXPlaying()?1:0;
        const auto update=csce_sync::update(p,role==2?&e:nullptr);
        coop_submit(update.c_str());
        char buf[csce_sync::capacity]{};
        csce_sync::Snapshot snapshot;
        if(coop_read(buf,sizeof(buf))<=0||!csce_sync::parse_snapshot(buf,snapshot)){
            environment_gate.clear();coop_hud=" | sync: waiting";return;
        }
        coop_hud=" | sync: "+std::to_string(snapshot.players.size())+"p";
        const bool environment_confirmed=role==1&&!Device.Paused()&&environment_gate.accept(snapshot,map,now);
        if(role!=1||Device.Paused())environment_gate.clear();
        if(snapshot.has_env) {
            coop_hud+=" | world";
            // Opt-in local testing only. No quest callbacks, inventory changes,
            // or rewinding A-Life timers. Ignore cross-map and transient weather FX.
            if(environment_confirmed&&snapshot.env.map==map) {
                const auto& host=snapshot.env;
                uint64_t target=0;
                const auto local=level.GetEnvironmentGameTime();
                if(clock_sync&&!environment.IsWFXPlaying()&&csce_sync::clock_target(host,snapshot.age_ms,local,target)){
                    level.SetEnvironmentGameTimeFactor(target,host.factor);
                    Msg("[CSCE] host clock corrected: %llu -> %llu",(unsigned long long)local,(unsigned long long)target);
                }
                if(weather_sync&&!host.fx&&!environment.IsWFXPlaying()&&host.weather!="unknown"&&
                   (!weather.c_str()||host.weather!=weather.c_str())&&
                   environment.WeatherCycles.find(shared_str(host.weather.c_str()))!=environment.WeatherCycles.end()){
                    environment.SetWeather(shared_str(host.weather.c_str()),true);
                    Msg("[CSCE] host weather applied: %s",host.weather.c_str());
                }
            }
        }
        if(coop_revision!=snapshot.revision) {
            coop_revision=snapshot.revision;
            Msg("[CSCE] shared revision=%llu players=%u environment=%u",(unsigned long long)snapshot.revision,(unsigned)snapshot.players.size(),snapshot.has_env?1u:0u);
            for(const auto& row:snapshot.players) {
                const auto& v=row.second;
                Msg("[CSCE] shared player id=%u map=%s hp=%.2f power=%.2f radiation=%.2f money=%u items=%u tasks=%u inventory_complete=%u tasks_complete=%u",
                    row.first,v.map.c_str(),v.health,v.power,v.radiation,v.money,v.count,v.task_count,v.complete,v.tasks_complete);
            }
        }
    }
    int last_gate=-1;
    bool attempted=false, visuals=false, animate=false, labels=false;
    csce_profile::Profiles profiles;
    csce_equipment::Catalog appearance_catalog;
    bool appearance_catalog_ready=false;
    static csce_equipment::Effects observe_player_effects(CActor& actor){
        auto& condition=actor.conditions();
        const float psy=condition.GetPsyHealth(),satiety=condition.GetSatiety(),
            max_power=condition.GetMaxPower();
        if(!std::isfinite(psy)||!std::isfinite(satiety)||!std::isfinite(max_power))return {};
        return {true,csce_equipment::quantize(psy),csce_equipment::quantize(satiety),
            csce_equipment::quantize(max_power)};
    }
    static csce_equipment::Look observe_player_look(CActor& actor){
        if(!actor.g_Alive())return {};
        const auto* camera=actor.cam_Active();
        if(!camera)return {};
        const auto direction=camera->Direction();
        return csce_equipment::observe_look(direction.x,direction.y,direction.z);
    }
    static csce_equipment::Grounding observe_grounding(CActor& actor){
        using G=csce_equipment::Grounding;
        if(!actor.g_Alive())return G::unknown;
        const auto state=actor.MovingState();
        auto* physics=actor.character_physics_support();
        auto* movement=physics?physics->movement():nullptr;
        if(!movement)return G::unknown;
        const auto environment=movement->Environment();
        if((state&mcClimb)||environment==CPHMovementControl::peAtWall)return G::climb;
        if(state&(mcLanding|mcLanding2))return G::landing;
        if(state&mcJump)return G::jump;
        if(state&mcFall)return G::fall;
        if(environment==CPHMovementControl::peInAir)return G::air;
        if(environment==CPHMovementControl::peOnGround)return G::ground;
        return G::unknown;
    }
    std::chrono::steady_clock::time_point next_native_inventory{};
    void native_inventory_frame(CActor& actor,const char* map,uint64_t incarnation,
            std::chrono::steady_clock::time_point now){
        if(!inv_scan_submit||!world_role||!world_role()||!actor.g_Alive()||!incarnation||
           now<next_native_inventory)return;
        next_native_inventory=now+std::chrono::seconds(1);
        csce_native_inventory::Snapshot scan;
        scan.native=actor.ID();scan.incarnation=incarnation;scan.map=map;
        const auto& all=actor.inventory().m_all;
        scan.total=static_cast<unsigned>(std::min<std::size_t>(all.size(),65535));
        scan.complete=all.size()<=csce_native_inventory::limit;
        for(auto* item:all){
            if(scan.items.size()>=csce_native_inventory::limit){scan.complete=false;break;}
            if(!item){scan.complete=false;continue;}
            const auto& object=item->object();
            const auto section=object.cNameSect();
            const auto condition=item->GetCondition();
            if(object.H_Parent()!=&actor||object.getDestroy()||object.ID()==u16(-1)||
               !section.c_str()||!std::isfinite(condition)||condition<0.f||condition>1.f){
                scan.complete=false;continue;
            }
            csce_native_inventory::Item row{section.c_str(),csce_equipment::quantize(condition),
                item->CurrPlace(),item->CurrSlot()};
            if(!csce_native_inventory::valid(row)||object.ID()==scan.native||
                !scan.items.emplace(object.ID(),std::move(row)).second)scan.complete=false;
        }
        const auto* active=actor.inventory().ActiveItem();
        const auto* outfit=actor.inventory().ItemFromSlot(OUTFIT_SLOT);
        const auto active_id=active?unsigned(active->object().ID()):65535u;
        const auto outfit_id=outfit?unsigned(outfit->object().ID()):65535u;
        if((!active||(active_id<65535&&scan.items.count(active_id)))&&
           (!outfit||(outfit_id<65535&&scan.items.count(outfit_id)))){
            scan.equipment_observed=true;
            scan.active=active_id;scan.outfit=outfit_id;
        }
        if(!csce_native_inventory::valid(scan))return;
        std::ostringstream wire;wire<<"NATIVEINVPUT ";csce_native_inventory::write(wire,scan);
        inv_scan_submit(wire.str().c_str());
    }
    void configure_appearance(CActor& actor){
        if(!appearance_catalog_ready&&pSettings){
            appearance_catalog.clear();
            for(const auto& profile:profiles)appearance_catalog.add(profile.model);
            for(const auto* section:pSettings->sections()){
                if(section&&section->Name.c_str()&&pSettings->line_exist(section->Name.c_str(),"actor_visual")){
                    const auto* asset=pSettings->r_string(section->Name.c_str(),"actor_visual");
                    if(asset&&*asset)appearance_catalog.add(asset);
                }
            }
            appearance_catalog_ready=true;
        }
        const auto base=actor.GetDefaultVisualOutfit();
        if(base.c_str())appearance_catalog.add(base.c_str());
    }
    std::map<unsigned,std::string> player_models;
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
    Status net_stats=nullptr;
    void net_console(const char* args){
        const std::string cmd=args?args:"";
        if(!cmd.empty()&&cmd!="status"){Msg("[CSCE net] status");return;}
        char buf[512]{};
        if(!net_stats||net_stats(buf,sizeof(buf))<=0){Msg("[CSCE net] No network statistics");return;}
        Msg("[CSCE net] %s",buf);
        Msg("[CSCE net] pose_rtt includes server response time; tx/rx are completed application bytes, not VPN traffic.");
    }
    Status party_read=nullptr;
    csce_party::Snapshot party_view;
    std::vector<std::string> party_lines;
    std::chrono::steady_clock::time_point next_party{};
    bool party_visible=true;
    void reset_party_view(){native_panel.cancel();csce_peer_markers::cache.clear();party_view={};party_lines.clear();next_party={};}
    void party_frame(CActor& actor,const char* map,std::chrono::steady_clock::time_point now){
        if(!party_read||now<next_party)return;
        next_party=now+std::chrono::milliseconds(250);
        party_lines.clear();
        char buf[csce_party::capacity]{};
        if(!world_role||!world_role()||party_read(buf,sizeof(buf))<=0||
           !csce_party::parse(buf,party_view)){csce_peer_markers::cache.clear();party_view={};return;}
        csce_peer_markers::cache.publish(party_view,now);
        csce_teamplay::Report team;
        const bool team_ok=teamplay_report(team)&&team.self==party_view.self&&team.host==party_view.host;
        party_lines.push_back("TEAM "+std::to_string(party_view.members.size())+"/4");
        for(const auto& m:party_view.members){
            if(m.id==party_view.self)continue;
            std::string row=csce_party::display(m,party_view.host);
            if(m.map=="-")row+=" | waiting for map";
            else {
                row+=" | "+m.map;
                if(m.map==map){
                    const auto& p=actor.Position();
                    const float dx=p.x-m.x,dy=p.y-m.y,dz=p.z-m.z;
                    row+=" | "+std::to_string(static_cast<unsigned>(std::sqrt(dx*dx+dy*dy+dz*dz)))+" m";
                }
                if(!m.alive)row+=" | inactive";
                else if(m.health>=0)
                    row+=" | HP "+std::to_string(m.health)+"% | ST "+std::to_string(m.power)+"%";
                else row+=" | stats unavailable";
            }
            auto signal=team.signals.find(m.id);
            if(team_ok&&signal!=team.signals.end()&&signal->second!=csce_teamplay::Signal::None)
                row+=" | "+std::string(csce_teamplay::label(signal->second));
            party_lines.push_back(std::move(row));
        }
    }
    void party_console(const char* args){
        const std::string cmd=args?args:"";
        if(cmd=="on"){party_visible=true;return;}
        if(cmd=="off"){party_visible=false;return;}
        if(cmd!="list"){Msg("[CSCE party] list | on | off");return;}
        if(!party_view.self){Msg("[CSCE party] Waiting for current roster");return;}
        for(const auto& m:party_view.members)
            Msg("[CSCE party] id=%u name=%s map=%s faction=%s host=%d self=%d hp=%d stamina=%d",
                m.id,m.name.c_str(),m.map.c_str(),m.faction.c_str(),m.id==party_view.host?1:0,
                m.id==party_view.self?1:0,m.health,m.power);
    }
    // Native menu uses the existing bridge: it never starts a second connection.
    using NativeRoster=int(*)(char*,unsigned,unsigned long long*);
    using NativeFetch=int(*)(unsigned long long,const char*);
    using NativeReady=int(*)(unsigned long long,int);
    NativeRoster native_roster=nullptr;
    NativeFetch native_fetch=nullptr;
    NativeReady native_ready=nullptr;
    Status lobby_read=nullptr,lobby_result=nullptr,combat_read=nullptr;
    NativeReady lobby_action=nullptr;
    bool lobby_report(csce_lobby::View& v){
        char b[csce_lobby::capacity]{};
        return lobby_read&&lobby_read(b,sizeof(b))>0&&csce_lobby::decode(b,v);
    }
    Status campaign_read=nullptr,campaign_result=nullptr;
    NativeReady campaign_mode=nullptr;
    Status teamplay_read=nullptr,teamplay_result=nullptr;
    NativeReady teamplay_signal=nullptr;
    bool teamplay_report(csce_teamplay::Report& r){
        char b[512]{};
        return teamplay_read&&teamplay_read(b,sizeof(b))>0&&csce_teamplay::parse(b,r);
    }
    bool campaign_report(csce_campaign_gate::Report& r){
        char b[512]{};
        return campaign_read&&campaign_read(b,sizeof(b))>0&&csce_campaign_gate::parse(b,r);
    }
    bool native_ready_pending=false;
    unsigned long long native_ready_epoch=0;
    csce_native_ui::Panel native_panel;
    std::string native_notice;
    csce_native_ui::Context native_context(csce_party::Snapshot& roster){
        csce_native_ui::Context c;
        c.configured=!env("CST_IP").empty()&&!env("CST_NAME").empty();
        if(!c.configured||!native_roster)return c;
        char buf[csce_party::capacity]{};
        if(native_roster(buf,sizeof(buf),&c.epoch)<=0||!csce_party::parse(buf,roster))return c;
        c.connected=true;c.self=roster.self;c.host=roster.host;
        for(const auto& m:roster.members)if(m.id==roster.self)c.loaded=m.map!="-";
        return c;
    }
    bool native_key(int k){
        if(k<0||k>7)return false;
        csce_party::Snapshot roster;
        const auto c=native_context(roster);
        csce_native_ui::Action action;
        const auto key=static_cast<csce_native_ui::Key>(k);
        if(key==csce_native_ui::Key::Toggle||key==csce_native_ui::Key::Next||key==csce_native_ui::Key::Previous)
            native_notice.clear();
        if(!native_panel.key(key,c,action))return false;
        if(action==csce_native_ui::Action::Ready||action==csce_native_ui::Action::Unready){
            if(native_ready&&native_ready(c.epoch,action==csce_native_ui::Action::Ready?1:0)){
                native_ready_pending=true;native_ready_epoch=c.epoch;
                native_notice="Readiness queued; awaiting server.";
            }else native_notice="Readiness unavailable or another request pending.";
        }else if(action==csce_native_ui::Action::TeamSignal){
            if(teamplay_signal&&teamplay_signal(c.epoch,int(native_panel.signal)))
                native_notice="Team signal queued.";
            else native_notice="Signal unavailable or pending.";
        }else if(action==csce_native_ui::Action::LobbyReady||action==csce_native_ui::Action::LobbyUnready||
                 action==csce_native_ui::Action::LobbyStart||action==csce_native_ui::Action::LobbyReopen){
            const int a=action==csce_native_ui::Action::LobbyReady?1:action==csce_native_ui::Action::LobbyUnready?0:
                action==csce_native_ui::Action::LobbyStart?2:3;
            if(lobby_action&&lobby_action(c.epoch,a))native_notice="Lobby request queued";
            else native_notice="Lobby unavailable, not ready or request pending";
        }else if(action==csce_native_ui::Action::CampaignGuard){
            csce_campaign_gate::Report r;
            if(campaign_mode&&campaign_report(r)&&campaign_mode(c.epoch,r.guard?0:1))
                native_notice="Campaign mode requested; awaiting server.";
            else native_notice="Campaign mode unavailable or request pending.";
        }else if(action==csce_native_ui::Action::Fetch){
            string_path path;
            FS.update_path(path,"$game_saves$","");
            if(native_fetch&&native_fetch(c.epoch,path)){
                watching_checkpoint=true;native_notice="Fetch queued; check transfer status.";
            }else native_notice="Fetch rejected: session changed or transfer pending.";
        }
        return true;
    }
    void native_close(){native_panel.close();native_notice.clear();}
    void native_frame(){
        // The game-level frame can be suspended while the original menu is open.
        // Complete the save rescan on the main thread, never the network thread.
        if(watching_checkpoint)checkpoint_frame();
        // This pump can run during actor teardown or without a level.
        // Scene and dialogue capture belong to the ready level frame.
        char team_reply[256]{};
        if(teamplay_result&&teamplay_result(team_reply,sizeof(team_reply))>0)
            native_notice=std::string("Server: ")+team_reply;
        char lobby_reply[256]{};
        if(lobby_result&&lobby_result(lobby_reply,sizeof(lobby_reply))>0)native_notice=std::string("Server: ")+lobby_reply;
        char campaign_reply[256]{};
        if(campaign_result&&campaign_result(campaign_reply,sizeof(campaign_reply))>0)
            native_notice=std::string("Server: ")+campaign_reply;
        if(!native_ready_pending)return;
        csce_party::Snapshot roster;
        const auto c=native_context(roster);
        if(!c.connected||c.epoch!=native_ready_epoch){
            native_ready_pending=false;native_notice="Session changed; readiness not confirmed.";return;
        }
        char result[256]{};
        if(story_status&&story_status(result,sizeof(result))>0){
            native_ready_pending=false;native_notice=std::string("Server: ")+result;
        }
    }
    bool cst_hud_frame_live=false;
    void release_hud(){
        cst_hud_frame_live=false;
        font.reset();
    }
    bool acquire_hud_font(){
        if(!cst_hud_frame_live||!g_pGameLevel||!Level().cst_hud_world.ready()||
           !csce_runtime::world_ready()||Device.IsAnselActive||!GEnv.Render||
           !pSettings||!pSettings->section_exist("hud_font_medium"))return false;
        if(!font)font.reset(new CGameFont("hud_font_medium"));
        return true;
    }
    void native_draw(){
        if(!acquire_hud_font())return;
        if(native_panel.hud!=csce_native_ui::Hud::Hidden&&
           peer_choice.sender&&g_pGameLevel&&world_role&&world_role()&&
           peer_choice.choice.map==Level().name().c_str()){
            const auto text=::cst_talk_choice_text(peer_choice.choice.text);
            const float edge=static_cast<float>(Device.dwWidth)-24.f;
            const float max_width=static_cast<float>(Device.dwWidth)*.38f;
            font->SetColor(0xffe6d9a8u);
            const std::string heading="CSCE | Player #"+std::to_string(peer_choice.sender);
            font->Out((std::max)(16.f,edge-font->SizeOf_(heading.c_str())),108.f,"%s",heading.c_str());
            std::istringstream words(text);std::string word,line;float y=132.f;unsigned lines=0;
            while(words>>word){
                auto next=line.empty()?word:line+" "+word;
                if(!line.empty()&&font->SizeOf_(next.c_str())>max_width){
                    font->Out((std::max)(16.f,edge-font->SizeOf_(line.c_str())),y,"%s",line.c_str());
                    y+=20.f;line=word;if(++lines>=4){line.clear();break;}
                }else line=std::move(next);
            }
            if(!line.empty())font->Out((std::max)(16.f,edge-font->SizeOf_(line.c_str())),y,"%s",line.c_str());
        }
        const float x=Device.dwWidth*.54f;
        const float width=Device.dwWidth*.43f;
        const float step=std::max(16.f,Device.dwHeight*.028f);
        float y=Device.dwHeight*(native_panel.open?.14f:.88f);
        const auto row=[&](std::string text,u32 color=0xffd5ddc0){
            if(y+step>Device.dwHeight*.98f)return;
            text=csce_native_ui::safe_text(std::move(text));
            while(text.size()>1&&font->SizeOf_(text.c_str())>width)text.pop_back();
            font->SetColor(color);font->Out(x,y,"%s",text.c_str());y+=step;
        };
        if(!native_panel.open){
            row("F9  |  Clear Sky: Cooperative Edition",0xff9ee7ff);
            font->OnRender();return;
        }
        csce_party::Snapshot roster;
        const auto c=native_context(roster);
        native_panel.reconcile(c);
        using csce_native_ui::Page;
        row("Clear Sky: Cooperative Edition",0xff9ee7ff);
        row(std::string("[ < ]  ")+csce_native_ui::page_name(native_panel.page)+"  [ > ]",0xffb7d99b);
        row("Left/Right: tabs   Esc/F9: close");
        switch(native_panel.page){
        case Page::Session:
            row(c.connected?(!c.host?"Online | Waiting for host":c.self==c.host?"Online | HOST":"Online | GUEST"):
                (c.configured?"Waiting for connection / loaded map":"Single player / co-op inactive"));
            if(c.configured){
                row("Player: "+env("CST_NAME"));
                row("Server: "+env("CST_IP")+":"+env("CST_PORT"));
            }
            row("Host or join via the Cooperative menu");
            row("Load a save to activate the bridge.");
            row("Reconnect is handled by the bridge.");
            if(travel_enabled){
                row(travel_waiting?"Group travel pending":"Group travel enabled");
                if(!travel_hud.empty())row(travel_hud);
            }
            break;
        case Page::Team:{
            if(!c.connected){row("No current roster");break;}
            csce_teamplay::Report team;
            const bool available=teamplay_report(team)&&team.self==c.self&&team.host==c.host;
            row(std::string("Signal: ")+csce_teamplay::label(static_cast<csce_teamplay::Signal>(native_panel.signal)));
            row("Enter: select / R: send or clear");
            row("Players: "+std::to_string(roster.members.size())+"/4");
            for(const auto& m:roster.members){
                auto name=csce_party::display(m,roster.host)+(m.id==roster.self?" [YOU]":"");
                auto it=team.signals.find(m.id);
                if(available&&it!=team.signals.end()&&it->second!=csce_teamplay::Signal::None)
                    name+=" | "+std::string(csce_teamplay::label(it->second));
                row(name);
                row("  "+m.map+(m.health<0?" | stats unavailable":
                    " | HP "+std::to_string(m.health)+"% | ST "+std::to_string(m.power)+"%"));
            }
            break;
        }
        case Page::Campaign:{
            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");
            row(scene_notice.c_str());
            row(dialogue_notice.c_str());
            row(quest_notice.c_str());
            if(native_focus_fresh.current()&&!native_focus_status.empty())row(native_focus_status.c_str());
            if(c.connected)row(story_hud.empty()?"Waiting for journal":story_hud);
            row("R: Ready   U: Not ready");
            csce_campaign_gate::Report r;
            if(c.connected&&campaign_report(r)){
                row(std::string("Strict travel: ")+(r.guard?"ON":"OFF"));
                row("Campaign ready: "+std::to_string(r.ready())+"/"+std::to_string(r.rows.size()));
                row("Host map: "+r.map);
                if(r.goal)row("Host task: "+r.active+" / goal "+std::to_string(r.goal));
                for(const auto& member:roster.members){
                    auto it=r.rows.find(member.id);
                    if(it!=r.rows.end())row(csce_party::display(member,roster.host)+": "+csce_campaign_gate::label(it->second));
                }
            }else row("Campaign consensus unavailable");
            if(c.self&&c.self==c.host)row("G: toggle strict group travel");
            row("Resume gameplay to refresh journals.");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        }
        case Page::Checkpoint:{
            char cp[160]{};
            row(c.connected?"Transfer status:":"No connected session");
            if(c.connected&&checkpoint_status&&checkpoint_status(cp,sizeof(cp))>0)row(cp);
            else row("Unavailable");
            row("Host publishes an existing named save.");
            row("Enter: fetch the published checkpoint.");
            if(native_panel.confirm){
                row("Enter again to confirm; Esc cancels.",0xffffd18a);
                row("A new save is downloaded, not loaded.");
            }
            row("Use original Load Game after receipt.");
            row("Shared world: start from one host checkpoint.");
            row("Console: cst_campaign history");
            row("cst_campaign fetch <revision>");
            if(!native_panel.usable(c))row("Load a map and connect first.");
            break;
        }
        case Page::Network:{
            char stats[512]{};
            row(c.connected?"Network metrics (this connection)":"Network unavailable");
            if(c.connected&&net_stats&&net_stats(stats,sizeof(stats))>0)
                for(const auto& token:csce_native_ui::tokens(stats))row(token);
            const auto timing=[&](const char* name,const csce_engine_opt::Timings& t){
                row(std::string(name)+" us avg/peak: "+std::to_string(t.mean())+"/"+std::to_string(t.peak_us)+
                    " n="+std::to_string(t.calls));
            };
            timing("Story",perf_story);timing("Zone",perf_zone);timing("Dynamic",perf_dynamic);
            row("RPC time includes server work.");
            row("Bytes exclude VPN packet overhead.");
            break;
        }
        case Page::Supplies:{
            csce_teamplay::Report team;
            if(!c.connected||!teamplay_report(team)||team.self!=c.self||team.host!=c.host){row("Supply overview unavailable");break;}
            row(team.frozen?"Stash: FROZEN / unavailable":"Stash: OPEN");
            row("Bread: "+std::to_string(team.bread));
            row("Bandage: "+std::to_string(team.bandage));
            row("Medkit: "+std::to_string(team.medkit));
            row("Uncertain transfers: "+std::to_string(team.uncertain));
            row("Read-only overview; cst_stash for transfers.");
            break;
        }
        case Page::Lobby:{
            csce_lobby::View v;
            if(!c.connected||!lobby_report(v)){row("Load a map and connect to refresh lobby");break;}
            if(v.self!=c.self||v.host!=c.host){row("Refreshing lobby");break;}
            row(v.released?"SESSION RELEASED":"WAITING FOR TEAM");
            row("Participants: "+std::to_string(v.members.size())+"/4");
            for(const auto& m:v.members){
                auto name=m.name.size()>20?m.name.substr(0,20):m.name;
                row(name+(m.id==v.host?" [HOST]":"")+(m.id==v.self?" [YOU]":"")+
                    (m.map=="-"?" | Loading":!m.alive?" | Unavailable":m.ready?" | Ready":" | Not ready"));
            }
            row("R: Ready   U: Not ready");
            if(c.self==c.host){
                row(v.can_start()?"Enter: Start session":"Start requires all ready on same map");
                row("G: Reopen lobby / reset readiness");
            }
            row("Coordination only; load saves manually.");
            break;
        }
        case Page::Combat:{
            char b[csce_combat_view::capacity]{};
            csce_combat_view::View view;
            bool scope_ok=false;
            if(c.connected&&c.loaded&&combat_read&&combat_read(b,sizeof(b))>0&&
               csce_combat_view::decode(b,view)&&view.owner==c.host){
                for(const auto& m:roster.members)
                    if(m.id==c.self&&m.map==view.map)scope_ok=true;
            }
            if(!scope_ok){row("Waiting for same-map host observations");break;}
            row("Host observations | "+view.map);
            row("Observed changes: "+std::to_string(view.last));
            if(view.rows.empty())row("No state changes observed");
            for(const auto& r:view.rows)row(csce_combat_view::label(r));
            row("Read-only | latest 4 | not hit attribution");
            break;
        }
        case Page::Display:
            row(std::string("Gameplay HUD: ")+csce_native_ui::hud_name(native_panel.hud));
            row("Enter: Compact / Full / Hidden");
            row("Applies to the CSCE overlay only.");
            row("Original game HUD is unchanged.");
            break;
        default:break;
        }
        if(!native_notice.empty())row(native_notice,0xffffd18a);
        font->OnRender();
    }

    void render_labels(){
        // Restore the session display removed in 0.16.6. No overhead names.
        if(native_panel.hud==csce_native_ui::Hud::Hidden||Device.IsAnselActive||env("CST_HUD")!="1"||
           (hud_text.empty()&&party_lines.empty()))return;
        if(!acquire_hud_font())return;
        font->SetColor(0xff9ee7ff);
        float y=36.f;
        // Split the old diagnostic summary at its separators, avoiding an
        // unreadably wide single line.
        if(native_panel.hud==csce_native_ui::Hud::Compact){
            font->Out(16.f,y,"%s",party_view.self?"CSCE | Online | F9 in pause menu":"CSCE | Waiting | F9 in pause menu");
            y+=24.f;
            if(!travel_hud.empty()){
                font->Out(16.f,y,"%s",travel_hud.c_str());
                y+=24.f;
            }
        }else if(!hud_text.empty()){
            std::string line;
            size_t pos=0;
            while(pos<hud_text.size()){
                const auto sep=hud_text.find(" | ",pos);
                const auto part=hud_text.substr(pos,sep==std::string::npos?sep:sep-pos);
                const auto candidate=line.empty()?part:line+" | "+part;
                if(!line.empty()&&font->SizeOf_(candidate.c_str())>Device.dwWidth*.80f){
                    font->Out(16.f,y,"%s",line.c_str());y+=20.f;line=part;
                }else line=candidate;
                if(sep==std::string::npos)break;
                pos=sep+3;
            }
            if(!line.empty()){font->Out(16.f,y,"%s",line.c_str());y+=24.f;}
        }
        if(party_visible){
            font->SetColor(0xffb7d99b);
            for(const auto& row:party_lines){
                font->Out(16.f,y,"%s",row.c_str());y+=20.f;
            }
        }
        font->OnRender();
    }
    static csce_presence::Vec presence_vec(const Fvector& v){return {v.x,v.y,v.z};}
    CstRemotePlayerObject* native_body_for(const Remote& p){
        if(!g_pGameLevel)return nullptr;
        const auto h=native_players.handle({p.id,p.binding,p.incarnation});
        if(h.id==csce_native_player::no_object)return nullptr;
        auto* object=csce_native_factory::find(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
        Fvector feet;unsigned motion;
        return object&&object->matches_peer({p.id,p.binding,p.incarnation})&&object->body_pose(feet,motion)?object:nullptr;
    }
    std::string native_focus_status;
    csce_native_player::Fresh native_focus_fresh;
    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){
        native_focus_status.clear();native_focus_fresh.clear();
        if(!std::isfinite(range)||range<=0.f)return false;
        CstRemotePlayerObject* selected=nullptr;
        std::string selected_name,selected_faction;
        float nearest=range;
        if(g_pGameLevel){
            for(const auto& item:native_players.entries()){
                const auto& entry=item.second;
                const auto& h=entry.handle;
                if(h.id==csce_native_player::no_object)continue;
                auto* object=csce_native_factory::find(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
                std::string candidate_name,candidate_faction;
                float hit=nearest;
                if(!object||!object->interaction_identity(entry.peer,candidate_name,candidate_faction)||
                   !object->body_pick(eye,dir,nearest,hit))continue;
                nearest=hit;selected=object;
                selected_name=std::move(candidate_name);selected_faction=std::move(candidate_faction);
            }
        }
        // A genuine closer fallback peer may still be selected. Never
        // select the raw proxy of an existing native body a second time.
        std::string fallback_name,fallback_faction;
        if(nearest>0.f&&proxy_player_target(eye,dir,nearest,fallback_name,fallback_faction)){
            name=std::move(fallback_name);faction=std::move(fallback_faction);return true;
        }
        if(!selected)return false;
        name=selected_name;faction=selected_faction;
        native_focus_status="Player: "+selected_name;
        const auto& state=selected->observed_actor_state();
        if(state.present){
            native_focus_status+=" | HP "+std::to_string((state.health+5)/10)+"%";
            native_focus_status+=" | Stamina "+std::to_string((state.power+5)/10)+"%";
            if(state.effects.present)
                native_focus_status+=" | Psy "+std::to_string((state.effects.psy+5)/10)+"%";
        }else native_focus_status+=" | Condition unavailable";
        native_focus_fresh.observe();
        return true;
    }
    bool proxy_player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){
        if(!labels||!visuals||!tick||!world_role||!world_role()||proxies.empty()||Device.IsAnselActive)return false;
        if(player_map!=Level().name().c_str())return false;
        auto* actor=smart_cast<CActor*>(Level().CurrentEntity());
        if(!actor||!actor->g_Alive())return false;
        // The native HUD already traced world geometry and normal objects.
        float nearest=std::min(5.f,range-.015f);const Remote* chosen=nullptr;
        for(const auto& item:proxies){
            if(!item.second||!item.second->ready())continue;
            const auto& p=item.second->last;if(!p.alive)continue;
            float hit=0;
            if(item.second->native_render||native_body_for(p))continue;
            const bool picked=csce_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit);
            if(picked){
                nearest=hit;chosen=&p;
            }
        }
        if(!chosen)return false;
        name=chosen->name;faction=chosen->faction;return true;
    }
    bool player_clip(CActor& actor,const Fvector& from,Fvector& to,Fvector& normal){
        if(!visuals||!tick||!world_role||!world_role()||proxies.empty()||!actor.g_Alive()||
            Level().CurrentControlEntity()!=&actor||player_map!=Level().name().c_str())return false;
        const float h=(actor.MovingState()&mcCrouch)?1.15f:1.75f;
        bool obstacle=false;Fvector obstacle_feet;float earliest=1.f;
        if(g_pGameLevel){
            for(const auto& item:native_players.entries()){
                const auto& entry=item.second;const auto& handle=entry.handle;
                if(handle.id==csce_native_player::no_object)continue;
                auto* native=csce_native_factory::find(Level(),static_cast<u16>(handle.id),handle.instance,handle.ticket);
                Fvector feet;unsigned motion;float t=1.f;
                if(!native||!native->matches_peer(entry.peer)||!native->body_pose(feet,motion))continue;
                if(csce_presence::clip(presence_vec(from),presence_vec(to),presence_vec(feet),h,motion,.62f,t)&&t<earliest){
                    earliest=t;obstacle=true;obstacle_feet=feet;
                }
            }
        }
        for(const auto& item:proxies){
            if(!item.second||!item.second->ready())continue;
            const auto& p=item.second->last;if(!p.alive)continue;
            // A native body is already considered above. Never count
            // the suppressed visual's stale pose as another participant.
            if(item.second->native_render||native_body_for(p))continue;
            Fvector feet;feet.set(p.x,p.y,p.z);unsigned motion=p.motion;
            float t=1.f;
            if(csce_presence::clip(presence_vec(from),presence_vec(to),presence_vec(feet),h,motion,.62f,t)&&t<earliest){
                earliest=t;obstacle=true;obstacle_feet=feet;
            }
        }
        if(!obstacle)return false;
        auto corrected=csce_presence::at(presence_vec(from),presence_vec(to),earliest);
        to.set(corrected.x,corrected.y,corrected.z);
        normal.set(to.x-obstacle_feet.x,0.f,to.z-obstacle_feet.z);
        if(normal.square_magnitude()>1e-6f)normal.normalize();else normal.set(0,0,0);
        return true;
    }
    std::map<unsigned,std::unique_ptr<Proxy>> proxies;
    std::map<unsigned,unsigned> player_failed;
    std::map<unsigned,std::uint64_t> player_bindings;
    csce_native_player::Registry native_players;
    csce_native_player::RetryBook native_retry;
    const CLevel* native_scope_level=nullptr;
    const xrServer* native_scope_server=nullptr;
    void retire_native_players(){
        const auto retired=native_players.take_retired();
        if(!g_pGameLevel||native_scope_level!=&Level()||native_scope_server!=Level().Server)return;
        for(const auto& h:retired)
            csce_native_factory::retire(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
    }
    void reset_native_players(){
        native_focus_status.clear();native_focus_fresh.clear();native_players.clear();retire_native_players();native_retry.clear();
        csce_native_player::recognition.clear();
        native_scope_level=nullptr;native_scope_server=nullptr;
    }
    bool present_native(CLevel& level,const Remote& p,const std::string& model,
                        std::chrono::steady_clock::time_point now){
        const csce_native_player::Peer key{p.id,p.binding,p.incarnation};
        if(!native_players.contains(key))return false;
        const auto h=native_players.handle(key);
        if(h.id!=csce_native_player::no_object){
            auto* object=csce_native_factory::find(level,static_cast<u16>(h.id),h.instance,h.ticket);
            if(object&&object->matches_peer(key)&&!object->getDestroy()&&csce_equipment::mesh_key(object->cNameVisual().c_str()?object->cNameVisual().c_str():"")==csce_equipment::mesh_key(model)&&object->apply_pose(p))
                return true;
            native_players.detach(key,h);retire_native_players();
        }
        if(!native_retry.allow(key,now))return false;
        auto* object=csce_native_factory::create(level,p.name,model,p);
        if(!object)return false;
        auto* engine_object=static_cast<IGameObject*>(object);
        const auto instance=reinterpret_cast<std::uintptr_t>(engine_object);
        if(!native_players.attach(key,{object->ID(),instance,object->reservation_ticket()},level.CurrentControlEntity()->ID())){
            csce_native_factory::retire(level,object->ID(),instance,object->reservation_ticket());return false;
        }
        Msg("[CSCE] native player ready: peer=%u local=%u",p.id,object->ID());
        return true;
    }
    std::string player_map;
    void clear_players() { reset_native_players(); player_models.clear(); proxies.clear(); player_failed.clear(); player_bindings.clear(); player_map.clear(); }
    std::chrono::steady_clock::time_point next{}, next_log{};
    void before_quick_load() {
        csce_runtime::world_ready()=false;
        release_hud();
        ::cst_talk_close();::cst_talk_choice_reset();
        ::cst_camera_reset();::cst_camera_follow_reset();
        peer_choice={};dialogue_host=0;dialogue_revision=0;
        next_capture={};last_choice_sender=0;last_choice_serial=0;watching_checkpoint=false;
        dialogue_notice="Dialogue: waiting";scene_notice="Host camera: waiting";
        Msg("[CSCE reload] begin: invalidate old world before object removal");
        native_close();native_ready_pending=false;
        end_travel();
        reset_zone_view();
        if(clear)clear();
        clear_players();
        clear_npc();
        replica.clear();
        hud_text.clear();
        reset_session();
        reset_interactions();
        reset_story_view();
        next=next_world=next_inv_scan={};
        Msg("[CSCE] cleared co-op state before quick load");
    }
    void shutdown() {
        release_hud();
        next_capture={};last_choice_sender=0;last_choice_serial=0;
        csce_shutdown::write("CST HUD disabled before shutdown");
        world_scratch.release();zone_scratch.release();story_scratch.release();dynamic_scratch.release();
        perf_zone={};perf_story={};perf_dynamic={};
        end_travel();
        teamplay_read=nullptr;teamplay_result=nullptr;teamplay_signal=nullptr;combat_read=nullptr;lobby_read=nullptr;lobby_result=nullptr;lobby_action=nullptr;campaign_read=nullptr;campaign_result=nullptr;campaign_mode=nullptr;native_roster=nullptr;native_fetch=nullptr;native_ready=nullptr;native_ready_pending=false;native_close();net_stats=nullptr;party_read=nullptr;reset_party_view();
        ::cst_talk_close();::cst_talk_choice_reset();peer_choice={};dialogue_choice_submit=nullptr;dialogue_choice_read=nullptr;dialogue_submit=nullptr;dialogue_read=nullptr;dialogue_host=0;dialogue_revision=0;dialogue_notice="Dialogue: waiting";::cst_camera_follow_reset();::cst_camera_reset();scene_submit=nullptr;scene_read=nullptr;scene_notice="Host camera: waiting";watching_checkpoint=false;checkpoint_history=nullptr;checkpoint_revision=nullptr; checkpoint_request=nullptr; checkpoint_status=nullptr;
        travel_enabled=false;
        travel_begin=nullptr; travel_status=nullptr; travel_cancel=nullptr;
        clear_players(); clear_npc(); font.reset(); hud_text.clear(); last_gate=-1; reset_session(); coop_submit=nullptr; coop_read=nullptr; clock_sync=false; weather_sync=false; inv_request=nullptr; inv_scan_submit=nullptr; inv_reply=nullptr; inv_enabled=false; next_inv_scan={}; next_native_inventory={}; dynamic_enable=nullptr;dynamic_submit=nullptr;dynamic_read=nullptr;inter_enable=nullptr;inter_submit=nullptr;inter_read=nullptr;interactions_enabled=false;doors_enabled=false;reset_interactions(); story_submit=nullptr;story_mark=nullptr;story_read=nullptr;story_status=nullptr;story_fresh_read=nullptr;reset_story_view();zone_enable=nullptr;zone_submit=nullptr;zone_read=nullptr;zone_reconcile=false;entity_replication=false;reset_zone_view();
        if(stop) stop();
        const bool unloaded=!module||FreeLibrary(module)!=FALSE;
        csce_runtime::controller().note_shutdown(unloaded);
        give_exchange=nullptr;give_receipt.clear();give_incarnation=0;next_give={};
        module=nullptr; tick=nullptr; status=nullptr; world_read=nullptr; world_status=nullptr; world_role=nullptr; world_submit=nullptr; capture_world=false; npc_visuals=false; native_npc=false;host_idle=health_sync=life_sync=busy_sync=false; npc_profiles={}; replica.clear(); next_world={}; stop=nullptr; remotes=nullptr; clear=nullptr; attempted=false; visuals=false;
        next={}; next_log={}; animate=false; labels=false; outfit=0; profiles={};
    }
    void setup() {
        if(!csce_runtime::permit_start())return;
        if(csce_runtime::controller().managed()&&!::cst_profile_verified()){
            csce_runtime::controller().profile_invalid();
            Msg("[CSCE] Runtime activation refused: mounted profile aliases do not match");
            return;
        }
        attempted=true;
        travel_enabled=env("CST_PARTY_TRAVEL")=="1";
        char enabled[8]{};
        visuals=GetEnvironmentVariableA("CST_VISUALS",enabled,sizeof(enabled))==1 && enabled[0]=='1';
        animate=env("CST_ANIMATIONS")=="1"; labels=env("CST_LABELS")=="1";
        configure_profiles();
        // Explicit opt-in; regular single-player does not load the DLL.
        char ip[64]{}, player[64]{}, port_text[16]{};
        DWORD ni=GetEnvironmentVariableA("CST_IP",ip,sizeof(ip));
        DWORD nn=GetEnvironmentVariableA("CST_NAME",player,sizeof(player));
        DWORD np=GetEnvironmentVariableA("CST_PORT",port_text,sizeof(port_text));
        if(!ni||ni>=sizeof(ip)||!nn||nn>=sizeof(player)) { Msg("[CSCE] missing or invalid CST_IP/CST_NAME; start multiplayer from the Cooperative menu"); return; }
        Msg("[CSCE] setup requested: %s:%s as %s",ip,np?port_text:"27040",player);
        unsigned long port=27040;
        if(np) { if(np>=sizeof(port_text)) return; char* end=nullptr; port=std::strtoul(port_text,&end,10); if(*end||!port||port>65535) { Msg("[CSCE] invalid CST_PORT"); return; } }
        // Load only the bridge placed beside xrGame.dll, not a search-path DLL.
        HMODULE own=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&attempted),&own)) { Msg("[CSCE] GetModuleHandleEx failed: %lu",(unsigned long)GetLastError()); return; }
        // attempted is in a static Hook allocated in xrGame's image.
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(own,path,32768);
        if(!n||n>=32768) { Msg("[CSCE] cannot locate xrGame.dll: %lu",(unsigned long)GetLastError()); return; }
        while(n && path[n-1]!=L'\\' && path[n-1]!=L'/') --n;
        constexpr wchar_t leaf[]=L"csce_bridge.dll";
        if(!n || n+sizeof(leaf)/sizeof(wchar_t)>32768) { Msg("[CSCE] invalid bridge path"); return; }
        std::memcpy(path+n,leaf,sizeof(leaf));
        module=LoadLibraryW(path);
        if(!module) { Msg("[CSCE] csce_bridge.dll not loaded, Win32 error %lu",(unsigned long)GetLastError()); return; }
        give_exchange=reinterpret_cast<GiveExchange>(GetProcAddress(module,"cst_give_work"));
        auto start=reinterpret_cast<Start>(GetProcAddress(module,"cst_start"));
        tick=reinterpret_cast<Tick>(GetProcAddress(module,"cst_pose_appearance"));
        status=reinterpret_cast<Status>(GetProcAddress(module,"cst_status"));
        stop=reinterpret_cast<Stop>(GetProcAddress(module,"cst_stop"));
        remotes=reinterpret_cast<Remotes>(GetProcAddress(module,"cst_remote_appearance"));
        native_roster=reinterpret_cast<NativeRoster>(GetProcAddress(module,"cst_ui_roster"));
        native_fetch=reinterpret_cast<NativeFetch>(GetProcAddress(module,"cst_ui_fetch"));
        native_ready=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_ui_ready"));
        campaign_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_read"));
        campaign_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_campaign_result"));
        lobby_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_lobby_read"));
        combat_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_combat_recent"));
        lobby_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_lobby_result"));
        lobby_action=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_lobby_action"));
        campaign_mode=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_campaign_mode"));
        teamplay_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_teamplay_read"));
        teamplay_result=reinterpret_cast<Status>(GetProcAddress(module,"cst_teamplay_result"));
        teamplay_signal=reinterpret_cast<NativeReady>(GetProcAddress(module,"cst_teamplay_signal"));
        net_stats=reinterpret_cast<Status>(GetProcAddress(module,"cst_net_stats"));
        party_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_party_read"));
        checkpoint_request=reinterpret_cast<CheckpointRequest>(GetProcAddress(module,"cst_checkpoint_request"));
        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));
        scene_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,"cst_cutscene_submit"));
        scene_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_cutscene_read"));
        dialogue_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,"cst_dialogue_submit"));
        dialogue_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_dialogue_read"));
        dialogue_choice_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,"cst_dialogue_choice_submit"));
        dialogue_choice_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_dialogue_choice_read"));
        checkpoint_history=reinterpret_cast<CheckpointHistory>(GetProcAddress(module,"cst_checkpoint_history"));
        checkpoint_revision=reinterpret_cast<CheckpointRevision>(GetProcAddress(module,"cst_checkpoint_fetch_revision"));
        travel_begin=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_travel_begin"));
        travel_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_travel_status"));
        travel_cancel=reinterpret_cast<Stop>(GetProcAddress(module,"cst_travel_cancel"));
        clear=reinterpret_cast<Clear>(GetProcAddress(module,"cst_clear_pose"));
        char style[8]{}; if(GetEnvironmentVariableA("CST_OUTFIT",style,sizeof(style))==1 && style[0]>='0' && style[0]<='3') outfit=style[0]-'0';
        if(!clear||!start||!tick||!status||!stop||!remotes||!start(ip,static_cast<unsigned>(port),player)) {
            Msg("[CSCE] bridge initialization failed"); shutdown(); attempted=true; return;
        }
        // Role is also needed by dialogue, scenes, story and remote players
        // in sessions that never request the large NPC snapshot.
        world_role=reinterpret_cast<WorldRole>(GetProcAddress(module,"cst_world_role"));
        capture_world=env("CST_ALIFE_CAPTURE")=="1";
        npc_visuals=env("CST_NPC_VISUALS")=="1";
        for(unsigned i=0;i<2;++i) {
            const std::string prefix=i==0?"CST_NPC_":"CST_MUTANT_";
            auto model=env(prefix+"MODEL");
            if(csce_profile::safe_asset(model,true)) npc_profiles[i].model=model;
            const char* cycles[]={"IDLE","WALK","RUN"};
            for(unsigned j=0;j<3;++j) {auto name=env(prefix+cycles[j]); if(csce_profile::safe_asset(name,false)) npc_profiles[i].cycles[j]=name;}
        }
        native_npc=env("CST_NATIVE_NPC")=="1";
        if(capture_world || native_npc || npc_visuals || env("CST_WORLD_DIAGNOSTICS")=="1") {
            auto enable=reinterpret_cast<WorldEnable>(GetProcAddress(module,"cst_world_enable"));
            auto read=reinterpret_cast<Status>(GetProcAddress(module,"cst_world_read"));
            world_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_world_status"));
            world_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_world_submit"));
            if(enable && read && enable(1)) world_read=read;
            else Msg("[CSCE] world diagnostics unavailable");
        }
        coop_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_sync_submit"));
        coop_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_sync_read"));
        clock_sync=env("CST_SYNC_CLOCK")=="1";weather_sync=env("CST_SYNC_WEATHER")=="1";
        Msg("[CSCE] shared state transport=%d clock=%d weather=%d",(coop_submit&&coop_read)?1:0,clock_sync?1:0,weather_sync?1:0);
        inv_request=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_inventory_request"));
        inv_scan_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_inventory_scan"));
        inv_reply=reinterpret_cast<Status>(GetProcAddress(module,"cst_inventory_reply"));
        inv_enabled=env("CST_SHARED_INVENTORY")=="1";
        if(inv_enabled)Msg("[CSCE] inventory lab: cst_inventory help; native stash: cst_stash help");
        dynamic_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_dynamic_enable"));
        dynamic_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_dynamic_submit"));
        dynamic_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_dynamic_read"));
        inter_enable=reinterpret_cast<InterEnable>(GetProcAddress(module,"cst_interact_enable"));
        inter_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_interact_submit"));
        inter_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_interact_read"));
        interactions_enabled=env("CST_INTERACTIONS")=="1";doors_enabled=interactions_enabled&&env("CST_DOOR_SYNC")=="1";
        Msg("[CSCE] interactions=%d door_pose=%d",interactions_enabled?1:0,doors_enabled?1:0);
        story_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_story_submit"));
        story_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_read"));
        story_fresh_read=reinterpret_cast<QuestRead>(GetProcAddress(module,"cst_story_fresh_read"));
        story_mark=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_story_mark"));
        story_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_status"));
        Msg("[CSCE] story journal transport=%d",story_submit&&story_read&&story_mark&&story_status?1:0);
        host_idle=env("CST_HOST_IDLE")=="1";health_sync=env("CST_NPC_HEALTH")=="1";
        life_sync=env("CST_NPC_LIFE")=="1";busy_sync=env("CST_NPC_BUSY")=="1";
        Msg("[CSCE] native NPC position reconciliation=%d",native_npc?1:0);
        zone_enable=reinterpret_cast<ZoneEnable>(GetProcAddress(module,"cst_zone_enable"));
        zone_submit=reinterpret_cast<WorldSubmit>(GetProcAddress(module,"cst_zone_submit"));
        zone_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_zone_read"));
        zone_reconcile=env("CST_ZONE_RECONCILE")=="1";
        entity_replication=env("CST_ENTITY_REPLICATION")=="1";
        Msg("[CSCE] cross-level zone transport=%d",zone_enable&&zone_submit&&zone_read?1:0);
        csce_runtime::controller().bridge_started();
        Msg("[CSCE] network bridge started");
    }
    void world_frame(CLevel& level,const char* map,std::chrono::steady_clock::time_point now) {
        if(!world_role || !world_read) return;
        const int role=world_role();
        if(role!=1 && (npc_owner||!npc_map.empty())) {replica.clear(); clear_npc();}
        if(now<next_world) return;
        next_world=now+(role==2?std::chrono::milliseconds(500):std::chrono::milliseconds(250));
        if(role==2 && capture_world && world_submit) {
            std::vector<csce_adapter::Entity> records;
            for(u32 i=0;i<level.Objects.o_count();++i) {
                auto* object=level.Objects.o_get_by_iterator(i);
                auto* e=smart_cast<CEntityAlive*>(object);
                if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
                records.push_back(describe(*e,map));
            }
            const auto captured=records.size();
            auto batch=csce_adapter::capture(map,level.GetGameTime(),std::move(records));
            if(batch.empty()) Msg("[CSCE] capture skipped (invalid scope or over limit)");
            else if(world_submit(batch.c_str())) {Msg("[CSCE] local A-Life snapshot queued");npc_hud=" | A-Life: "+std::to_string(captured);}
        } else if(role==1) {
            auto& snapshot=world_scratch.get(csce_adapter::capacity); int n=world_read(snapshot.data(),static_cast<unsigned>(snapshot.size()));
            if(n<=0) {
                if(replica.owner)Msg("[CSCE A-Life authority] cleared reason=world_unavailable");
                replica.clear();clear_npc();return;
            }
            csce_adapter::Changes changes;
            const auto prior_revision=replica.revision;
            if(static_cast<std::size_t>(n)<snapshot.size()&&
               replica.apply(std::string_view(snapshot.data(),static_cast<std::size_t>(n)),map,changes)) {
                if(npc_owner!=replica.owner || npc_map!=map) {clear_npc();npc_owner=replica.owner;npc_map=map;}
                if(replica.revision!=prior_revision)npc_scan=now;
                if(npc_visuals&&!native_npc&&npc_tracks.update(replica,seconds(now))) Msg("[CSCE] NPC replica records=%u added=%u removed=%u updated=%u",unsigned(replica.records.size()),changes.added,changes.removed,changes.updated);
            }
        }
    }
    void npc_frame(CLevel& level,CActor& actor,const char* map,std::chrono::steady_clock::time_point now) {
        if(!world_read || !world_role || world_role()!=1) return;
        if(!actor.GetSpatialData().space) {clear_npc();return;}
        // Native AI consumes replica.records directly. Avoid copying and
        // interpolating every detailed NPC solely for disabled previews.
        std::vector<csce_npc::Pose> poses;
        if(npc_visuals&&!native_npc)poses=npc_tracks.visible(map,seconds(now));
        if(now>=npc_scan) {
            npc_scan=now+std::chrono::milliseconds(500);
            npc_local.clear();npc_blocked.clear();
            for(u32 i=0;i<level.Objects.o_count();++i) {
                auto* object=level.Objects.o_get_by_iterator(i);
                auto* e=smart_cast<CEntityAlive*>(object);
                if(!e || smart_cast<CActor*>(object) || e->ID()==u16(-1) || e->H_Parent() || e->GetTmpPreDestroy()) continue;
                npc_local.push_back(describe(*e,map));
            }
            expansion_frame(level,actor,map);
            if(!replica.records.empty())reconcile_npcs(level,actor,map);
            else {if(unified_authority.clear()){
                Msg("[CSCE A-Life authority] cleared reason=empty_world");csce_zone::mailbox.reset();
            }csce_spawn_profile::catalogue.clear();csce_ai_authority::revoke();npc_bindings.clear();npc_pending=npc_unmatched=npc_excluded=npc_health_applied=npc_idle_applied=npc_life_applied=0;native_applied=native_matched=native_skipped=0;}
            unsigned matched=0,ambiguous=0,diverged=0,dead=0,humans=0,mutants=0;
            std::map<std::string,std::pair<unsigned,const csce_adapter::Entity*>> diagnostic_index;
            auto diag_key=[](const csce_adapter::Entity& e){
                const auto& d=e.detail;
                if(!d.present||d.section=="-"||(!d.story&&d.name=="-"))return std::string{};
                return e.kind+"|"+d.section+"|"+(d.story?"s:"+std::to_string(d.story):"n:"+d.name);
            };
            for(const auto& local:npc_local){
                const auto k=diag_key(local);if(k.empty())continue;
                auto& slot=diagnostic_index[k];++slot.first;slot.second=&local;
            }
            for(const auto& entry:replica.records) {
                const auto& remote=entry.second;
                if(remote.kind=="npc")++humans;else ++mutants;
                if(!remote.alive)++dead;
                unsigned count=0;const csce_adapter::Entity* native=nullptr;
                auto found=diagnostic_index.find(diag_key(remote));
                if(found!=diagnostic_index.end()){count=found->second.first;native=found->second.second;}
                if(count==1) {
                    ++matched;
                    if(native->alive!=remote.alive||csce_npc::distance(*native,remote)>3.f)++diverged;
                } else if(count>1)++ambiguous;
            }
            if(npc_visuals&&!native_npc)for(const auto& pose:poses)if(csce_npc::suppressed(pose,npc_local))npc_blocked.insert(pose.entity.id);
            npc_hud=" | A-Life: "+std::to_string(matched)+"/"+std::to_string(replica.records.size())+" matched";
            npc_hud+=" | loaded "+std::to_string(npc_local.size());
            if(native_npc){
                npc_hud+=" | native "+std::to_string(native_applied)+"/"+std::to_string(native_matched);
                npc_hud+=" pending "+std::to_string(npc_pending)+" host unmatched "+std::to_string(npc_unmatched)+" profile mismatch "+std::to_string(npc_bindings.profile_mismatch())+" model mismatch "+std::to_string(npc_bindings.model_mismatch())+" guest-only keys "+std::to_string(npc_bindings.guest_only())+" excluded "+std::to_string(npc_excluded);
                npc_hud+=" HP "+std::to_string(npc_health_applied)+" hold "+std::to_string(npc_idle_applied)+" life "+std::to_string(npc_life_applied);
                npc_hud+=" | host AI leases"+npc_bindings.behavior().text();
            }
            if(roster.owner)npc_hud+=" | "+shared_report.summary();
            if(roster.owner)npc_hud+=" | squads "+std::to_string(roster.squads.size());
            if(host_idle||health_sync||life_sync||busy_sync)npc_hud+=" | AI "+std::to_string(idle_count)+" HP "+std::to_string(health_count)+" life "+std::to_string(life_count)+" busy "+std::to_string(busy_count)+" pose "+std::to_string(pose_count);
            Msg("[CSCE] Living Zone: host NPCs=%u mutants=%u dead=%u matched=%u ambiguous=%u divergent=%u suppressed=%u",
                humans,mutants,dead,matched,ambiguous,diverged,(unsigned)npc_blocked.size());
        }
        // Native test must not hide a matching failure behind a render-only proxy.
        if(!npc_visuals||native_npc){npc_proxies.clear();npc_live_profiles.clear();return;}
        std::sort(poses.begin(),poses.end(),[&](const auto& a,const auto& b){
            const auto& pos=actor.Position();
            auto dist=[&](const auto& e){const float x=e.x-pos.x,y=e.y-pos.y,z=e.z-pos.z;return x*x+y*y+z*z;};
            return dist(a.entity)<dist(b.entity);
        });
        std::map<unsigned,bool> keep;
        unsigned previews=0;
        for(const auto& pose:poses) {
            const auto& e=pose.entity;
            if(npc_blocked.count(e.id)||!e.detail.present||e.detail.model=="-"||!csce_detail::model_path(e.detail.model))continue;
            const auto& pos=actor.Position();
            const float dx=e.x-pos.x,dy=e.y-pos.y,dz=e.z-pos.z;
            if(dx*dx+dy*dy+dz*dz>70.f*70.f||previews>=24)continue;
            ++previews;
            const unsigned style=e.kind=="npc"?0u:1u;
            auto& cfg=npc_live_profiles[e.id];
            auto& proxy=npc_proxies[e.id];
            if(cfg.model!=e.detail.model || (proxy&&proxy->outfit!=style)) {
                proxy.reset();npc_failed.erase(e.id);cfg={};cfg.model=e.detail.model;
            }
            keep[e.id]=true;
            if(!proxy) {
                if(npc_failed.count(e.id))continue;
                if(!FS.exist("$game_meshes$",cfg.model.c_str())){npc_failed[e.id]=style;continue;}
                proxy.reset(new Proxy(*actor.GetSpatialData().space,nullptr,cfg,style,true,style==0));
                if(style==1&&!proxy->creature_cycles(cfg)){npc_failed[e.id]=style;proxy.reset();continue;}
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
        for(auto it=npc_live_profiles.begin();it!=npc_live_profiles.end();) {
            if(!keep.count(it->first)) it=npc_live_profiles.erase(it);else ++it;
        }
    }
    void frame(CLevel& level) {
        int gate=0;
        if(GEnv.isDedicatedServer) gate=1;
        else if(!level.game) gate=2;
        else if(!level.game_configured) gate=3;
        else if(!IsGameTypeSingle()) gate=4;
        else if(!smart_cast<CActor*>(level.CurrentEntity())) gate=5;
        else { auto name=level.name(); if(!name.c_str() || !name.c_str()[0]) gate=6; }
        if(!gate&&(!g_actor||!level.CurrentControlEntity()||level.CurrentEntity()!=g_actor||g_actor->getDestroy()||
                   !g_actor->cst_incarnation()))gate=7;
        const bool cst_actor_ready=!gate&&level.CurrentControlEntity()==g_actor;
        if(level.cst_hud_world.observe_actor(cst_actor_ready,cst_actor_ready?g_actor->cst_incarnation():0))
            Msg("[CSCE reload] native actor ready; releasing cooperative gate incarnation=%llu",
                static_cast<unsigned long long>(g_actor->cst_incarnation()));
        csce_runtime::world_ready()=cst_actor_ready&&level.cst_hud_world.ready();
        cst_hud_frame_live=csce_runtime::world_ready();
        if(!cst_hud_frame_live)font.reset();
        if(level.cst_hud_world.replication_blocked()){
            csce_runtime::world_ready()=false;
            return;
        }
        if(gate!=last_gate) {
            last_gate=gate;
            const char* reasons[]={"ready","dedicated server","no game","game not configured","not single player","no current actor","no map","native actor not spawned"};
            Msg("[CSCE 0.79.0] frame hook active: %s; network requested=%d",reasons[gate],(!env("CST_IP").empty()&&!env("CST_NAME").empty())?1:0);
        }
        if(gate!=0) {end_travel();reset_party_view();hud_text.clear();reset_session();reset_interactions();reset_story_view();reset_zone_view();}
        if(gate) { clear_players(); clear_npc(); replica.clear(); if(clear) clear(); return; }
        auto* actor=g_actor;
        auto map=level.name();
        if(csce_runtime::controller().blocked())return;
        if(!attempted) setup();
        if(!tick) { if(env("CST_HUD")=="1") hud_text="CSCE | bridge inactive"; return; }
        auto now=std::chrono::steady_clock::now();
        if(now>=next) {
            next=now+std::chrono::milliseconds(50);
            const auto& p=actor->Position();
            const auto& d=actor->XFORM().k;
            const auto state=actor->MovingState();
            unsigned motion=0;
            if(state & (mcJump|mcFall)) motion=5;
            else if(state & mcClimb) motion=6;
            else if(state & mcCrouch) motion=4;
            else if(state & mcSprint) motion=3;
            else if(state & mcAnyMove) motion=(state & mcAccel)?2:1;
            const auto faction=actor->CharacterInfo().Community().id();
            const auto* key=faction.c_str();
            const auto incarnation=actor->cst_incarnation();
            configure_appearance(*actor);
            std::string appearance="-";
            unsigned current_outfit=outfit;
            if(csce_runtime::controller().managed()){
                const auto visual=actor->cNameVisual();
                const auto mesh=csce_equipment::mesh_key(visual.c_str()?visual.c_str():"");
                if(csce_equipment::valid_wire(mesh)&&appearance_catalog.contains(mesh))appearance=mesh;
                std::array<std::string,2> models{{profiles[0].model,profiles[1].model}};
                std::array<bool,2> available{{!models[0].empty()&&FS.exist("$game_meshes$",models[0].c_str()),
                    !models[1].empty()&&FS.exist("$game_meshes$",models[1].c_str())}};
                current_outfit=csce_equipment::choose(visual.c_str()?visual.c_str():"",models,available).slot;
            }
            if(incarnation&&tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,current_outfit,
                key&&*key?key:"-",actor->g_Alive()?1u:0u,actor->ID(),incarnation,csce_equipment::actor_presentation(appearance,csce_attachment::observe(*actor),
                    {true,actor->g_Alive()?csce_equipment::quantize(actor->conditions().GetHealth()):0u,
                    csce_equipment::quantize(actor->conditions().GetPower()),
                    csce_equipment::quantize(actor->conditions().GetRadiation()),
                    static_cast<unsigned>(std::min<std::size_t>(actor->inventory().m_all.size(),65535)),
                    actor->get_money(),observe_grounding(*actor),observe_player_look(*actor),observe_player_effects(*actor)},csce_attachment::held(*actor),csce_attachment::torch_on(*actor)).c_str()))
            {
                native_inventory_frame(*actor,map.c_str(),incarnation,now);
                give_frame(level,*actor,now);
            }
        }
        world_frame(level,map.c_str(),now);
        // Keep captures alive in normal play with the main menu closed.
        // Renew the 1.25 s NPC hold without searching the roster every frame.
        if (cst_actor_ready && now >= next_capture) {
            next_capture=now+std::chrono::milliseconds(200);
            scene_frame();
            dialogue_frame();
        }
        session_frame(level,*actor,map.c_str(),now);
        inventory_frame(level,*actor,map.c_str(),now);
        interactions_frame(level,*actor,map.c_str(),now);
        dynamic_frame(level,*actor,map.c_str(),now);
        story_frame(level,map.c_str(),now);
        zone_frame(map.c_str(),now);
        travel_frame(level,*actor);
        checkpoint_frame();
        party_frame(*actor,map.c_str(),now);
        npc_frame(level,*actor,map.c_str(),now);
        Remote peers[3]{}; int count=remotes(map.c_str(),peers,3);
        if(count<0||count>3)count=0;
        if(player_map!=map.c_str()) { clear_players(); player_map=map.c_str(); }
        std::vector<csce_native_player::Peer> desired;
        const bool native_mode=visuals&&csce_runtime::controller().managed()&&
            cst_profile_verified()&&level.Server&&world_role&&world_role();
        if(native_mode){
            if(native_scope_level!=&level||native_scope_server!=level.Server){
                reset_native_players();
                native_scope_level=&level;native_scope_server=level.Server;
            }
            for(int i=0;i<count;++i)desired.push_back({peers[i].id,peers[i].binding,peers[i].incarnation});
            if(!native_players.update(map.c_str(),desired))count=0;
            retire_native_players();
            if(!count)desired.clear();
            native_retry.prune(desired);
        }else reset_native_players();
        if(visuals && actor->GetSpatialData().space) {
            for(auto it=player_bindings.begin();it!=player_bindings.end();){
                bool present=false;
                for(int i=0;i<count;++i)if(peers[i].id==it->first)present=true;
                if(!present){player_models.erase(it->first);it=player_bindings.erase(it);}else ++it;
            }
            for(auto it=player_failed.begin();it!=player_failed.end();) {
                bool present=false;
                for(int i=0;i<count;++i) if(peers[i].id==it->first && peers[i].outfit==it->second) present=true;
                if(!present) it=player_failed.erase(it); else ++it;
            }
            for(auto it=proxies.begin();it!=proxies.end();) {
                bool present=false; for(int i=0;i<count;++i) if(peers[i].id==it->first) present=true;
                if(!present) it=proxies.erase(it); else ++it;
            }
            for(int i=0;i<count;++i) {
                const auto& peer=peers[i];
                if(peer.outfit>=profiles.size())continue;
                auto selected_profile=profiles[peer.outfit];
                csce_equipment::Presentation presentation;
                csce_equipment::parse_presentation(peer.appearance,presentation);
                const auto requested=appearance_catalog.resolve(presentation.mesh,selected_profile.model);
                if(!requested.empty()&&FS.exist("$game_meshes$",requested.c_str()))selected_profile.model=requested;
                auto& known_model=player_models[peer.id];
                if(known_model!=selected_profile.model){
                    proxies.erase(peer.id);player_failed.erase(peer.id);known_model=selected_profile.model;
                }
                // Native objects are primary. A failed fallback visual
                // allocation must not prevent native creation or updates.
                const bool native_present=native_mode&&present_native(level,peer,selected_profile.model,now);
                if(native_mode){
                    const csce_native_player::Peer key{peer.id,peer.binding,peer.incarnation};
                    const auto h=native_players.handle(key);
                    if(h.id!=csce_native_player::no_object){
                        auto* native=csce_native_factory::find(level,static_cast<u16>(h.id),h.instance,h.ticket);
                        if(!native||peer.outfit>=profiles.size()||
                           csce_equipment::mesh_key(native->cNameVisual().c_str()?native->cNameVisual().c_str():"")!=
                           csce_equipment::mesh_key(selected_profile.model)){
                            native_players.detach(key,h);retire_native_players();
                            native_retry.erase(key);
                        }
                    }
                }
                auto& binding=player_bindings[peer.id];
                if(binding!=peer.binding){
                    proxies.erase(peer.id);player_failed.erase(peer.id);binding=peer.binding;
                }
                auto failed=player_failed.find(peer.id);
                if(failed!=player_failed.end() && failed->second==peer.outfit) continue;
                auto& proxy=proxies[peer.id];
                if(proxy && proxy->outfit!=peer.outfit) proxy.reset();
                const bool fresh=!proxy;
                if(!proxy && peer.outfit<profiles.size()) proxy.reset(new Proxy(*actor->GetSpatialData().space,nullptr,selected_profile,peer.outfit,animate,true));
                if(proxy){
                    proxy->native_render=native_present;
                    proxy->move(peer);
                }
                if(!proxy || !proxy->ready()) {
                    Msg("[CSCE] player proxy unavailable: id=%u name=%s outfit=%u",peer.id,peer.name,peer.outfit);
                    player_failed[peer.id]=peer.outfit;
                    proxies.erase(peer.id);
                    continue;
                }
                if(fresh) Msg("[CSCE] player proxy ready: id=%u name=%s outfit=%u",peer.id,peer.name,peer.outfit);
            }
        } else { reset_native_players(); player_models.clear(); proxies.clear(); player_failed.clear(); player_bindings.clear(); }
        const unsigned ready_models=static_cast<unsigned>(std::count_if(proxies.begin(),proxies.end(),[](const auto& entry){return entry.second && entry.second->ready();}));
        if(now>=next_log) {
            for(int i=0;i<count;++i) Msg("[CSCE] peer %s motion=%u outfit=%u yaw=%.2f",peers[i].name,peers[i].motion,peers[i].outfit,peers[i].yaw);
            Msg("[CSCE] remote players on map: %d; visual preview: %d; ready models: %u",count,visuals?1:0,ready_models);
            next_log=now+std::chrono::seconds(2);
            char buffer[8192]{}; status(buffer,sizeof(buffer)); Msg("[CSCE] %s",buffer);
            if(env("CST_HUD")=="1") {
                std::string state(buffer);
                if(state.rfind("STATE ",0)==0) { hud_text="CSCE | Online | other players on map: "+std::to_string(count); if(visuals) hud_text+=" | models: "+std::to_string(ready_models); hud_text+=coop_hud+npc_hud+inter_hud+dynamic_hud+story_hud+zone_hud+travel_hud; if(inv_enabled)hud_text+=" | Inv lab"+stash_hud; }
                else if(state.rfind("ERROR",0)==0) hud_text="CSCE | Connection error";
                else if(state=="RECONNECTING") hud_text="CSCE | Reconnecting";
                else hud_text="CSCE | Connecting";
            } else hud_text.clear();
            if(world_read) {
                if(world_status) { char result[128]{}; if(world_status(result,sizeof(result))>=0) Msg("[CSCE] world status=%s role=%d",result,world_role?world_role():0); }
                auto& snapshot=world_scratch.get(csce_adapter::capacity);
                if(world_read(snapshot.data(),static_cast<unsigned>(snapshot.size()))>0) {
                    // Log only header; do not apply remote data to local A-Life yet.
                    if(auto* end=std::strchr(snapshot.data(),'|')) *end=0;
                    Msg("[CSCE] %s",snapshot.data());
                }
            }
        }
    }
};
static Hook hook;
inline void frame(CLevel& level) { hook.frame(level); }
inline void shutdown() { hook.shutdown(); }
inline void before_quick_load() { hook.before_quick_load(); }
inline void render() { hook.render_labels(); }
inline void inventory_command(const char* args) { hook.inventory_command(args); }
inline void interaction_command(const char* args) { hook.interaction_command(args); }
inline void story_command(const char* args) { hook.story_console(args); }
inline void alife_command(const char* args) { hook.expansion_command(args); }
inline void zone_command(const char* args) { hook.zone_console(args); }
}
#else
namespace csce_engine { inline void frame(CLevel&) {} inline void shutdown() {} inline void before_quick_load() {} inline void render() {} inline void inventory_command(const char*) {} inline void interaction_command(const char*) {} inline void story_command(const char*) {} inline void alife_command(const char*) {} inline void zone_command(const char*) {} }
#endif
