#pragma once
#include <stdint.h>
struct CstRemotePlayer { uint32_t id; float x,y,z; char name[49]; };
struct CstRemotePose { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49]; };
struct CstPresence { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49],faction[49]; uint32_t alive; };
struct CstReplicaPresence { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49],faction[49]; uint32_t alive; uint64_t binding,incarnation; };
struct CstAppearancePresence { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49],faction[49]; uint32_t alive; uint64_t binding,incarnation; char appearance[161]; };
#ifdef _WIN32
#ifdef CST_BUILD
#define CST_API __declspec(dllexport)
#else
#define CST_API __declspec(dllimport)
#endif
#else
#define CST_API __attribute__((visibility("default")))
#endif
extern "C" {
CST_API int cst_start(const char* ip, unsigned port, const char* name);
CST_API int cst_tick(const char* level, float x, float y, float z);
CST_API int cst_pose(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit);
CST_API int cst_remote_poses(const char* level,CstRemotePose* output,unsigned capacity);
CST_API int cst_pose_profile(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,const char* faction,unsigned alive);
CST_API int cst_remote_presence(const char* level,CstPresence* output,unsigned capacity);
CST_API int cst_clear_pose();
CST_API int cst_status(char* output, unsigned capacity);
// Returns the number of records copied (max 3), or -1 on invalid arguments.
CST_API int cst_remote_players(const char* level, CstRemotePlayer* output, unsigned capacity);
// Experimental world transport, disabled by default. Submit a complete text transaction.
CST_API int cst_world_enable(int enabled);
CST_API int cst_world_submit(const char* commands);
// Return byte count, or -1 if buffer insufficient; no truncated snapshots.
CST_API int cst_world_read(char* output,unsigned capacity);
CST_API int cst_world_status(char* output,unsigned capacity);
// 0 disconnected, 1 guest, 2 host.
CST_API int cst_world_role();
// Shared session telemetry; only the host may include environment metadata.
CST_API int cst_sync_submit(const char* update);
CST_API int cst_sync_read(char* output,unsigned capacity);
// Single-flight asynchronous inventory command. No automatic mutation retries.
CST_API int cst_inventory_request(const char* command);
CST_API int cst_inventory_reply(char* output,unsigned capacity);
CST_API int cst_inventory_scan(const char* scan);
CST_API int cst_interact_enable();
CST_API int cst_interact_submit(const char* scan);
CST_API int cst_interact_read(char* output,unsigned capacity);
CST_API int cst_story_submit(const char* scan);
CST_API int cst_story_read(char* output,unsigned capacity);
CST_API int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample);
CST_API int cst_give_work(const char* request,char* output,unsigned capacity);
CST_API int cst_give_submit(const char* raw,uint64_t* serial);
CST_API int cst_give_read(uint64_t serial,char* output,unsigned capacity,unsigned* self);
CST_API int cst_story_mark(const char* command);
CST_API int cst_story_status(char* output,unsigned capacity);
CST_API int cst_zone_enable();
CST_API int cst_zone_submit(const char* scan);
CST_API int cst_zone_read(char* output,unsigned capacity);
CST_API int cst_travel_begin(const char* route);
CST_API void cst_travel_cancel();
CST_API int cst_travel_status(char* output, unsigned capacity);
CST_API int cst_checkpoint_request(int publish,const char* path);
CST_API int cst_checkpoint_status(char* output,unsigned capacity);
CST_API int cst_party_read(char* output,unsigned capacity);
CST_API int cst_dynamic_enable();
CST_API int cst_dynamic_submit(const char* scan);
CST_API int cst_dynamic_read(char* output,unsigned capacity);
CST_API int cst_net_stats(char* output,unsigned capacity);
CST_API int cst_ui_roster(char* output,unsigned capacity,unsigned long long* epoch);
CST_API int cst_ui_fetch(unsigned long long epoch,const char* path);
CST_API int cst_ui_ready(unsigned long long epoch,int ready);
CST_API int cst_campaign_read(char* output,unsigned capacity);
CST_API int cst_campaign_mode(unsigned long long epoch,int desired);
CST_API int cst_campaign_result(char* output,unsigned capacity);
CST_API int cst_teamplay_read(char* output,unsigned capacity);
CST_API int cst_teamplay_signal(unsigned long long epoch,int signal);
CST_API int cst_teamplay_result(char* output,unsigned capacity);
CST_API int cst_checkpoint_history();
CST_API int cst_checkpoint_fetch_revision(unsigned long long revision,const char* path);
CST_API int cst_pose_actor(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation);
CST_API int cst_pose_replica(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation);
CST_API int cst_remote_replicas(const char* level,CstReplicaPresence* output,unsigned capacity);
CST_API int cst_lobby_read(char* output,unsigned capacity);
CST_API int cst_lobby_action(unsigned long long epoch,int action);
CST_API int cst_lobby_result(char* output,unsigned capacity);
CST_API int cst_combat_recent(char* output,unsigned capacity);
CST_API int cst_cutscene_submit(const char* fields);
CST_API int cst_cutscene_read(char* output,unsigned capacity);
CST_API int cst_dialogue_submit(const char* fields);
CST_API int cst_dialogue_read(char* output,unsigned capacity);
CST_API int cst_dialogue_choice_submit(const char* fields);
CST_API int cst_dialogue_choice_read(char* output,unsigned capacity);
CST_API int cst_pose_appearance(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation,const char* appearance);
CST_API int cst_remote_appearance(const char* level,CstAppearancePresence* output,unsigned capacity);
CST_API void cst_stop();
}
