#include "net.hpp"
#include "csce_netopt.hpp"
#include "remote_players.hpp"
#include "world_state.hpp"
#include "csce_session.hpp"
#include "csce_world_authority.hpp"
#include "csce_party.hpp"
#include "csce_lobby.hpp"
#include "csce_inventory.hpp"
#include "csce_native_stash.hpp"
#include "csce_teamplay.hpp"
#include "csce_persistent_world.hpp"
#include "csce_save_history.hpp"
#include "csce_campaign_catalog.hpp"
#include "csce_actor_registry.hpp"
#include "csce_player_equipment.hpp"
#include "csce_native_transfer.hpp"
#include <random>
#include "csce_give_client.hpp"
#include "csce_character_archive.hpp"
#include "csce_unified_alife.hpp"
#include "csce_world_archive.hpp"
#include "csce_campaign_boot.hpp"
#include "csce_cutscene.hpp"
#include "csce_dialogue.hpp"
#include "csce_campaign_progress.hpp"
#include "csce_campaign_revision.hpp"
#include "csce_shared_saves.hpp"
#include "csce_character_profiles.hpp"
#include "csce_server_browser.hpp"
#include "csce_scale_metrics.hpp"
static csce_scale::Metrics cst_transport_metrics;
#include "csce_replication_lab.hpp"
static csce_lab::Room cst_replication_lab;
static bool cst_lab_enabled=false;
#include "csce_admin.hpp"
static csce_admin::Gate cst_access;
#include "csce_pre_session.hpp"
#include "csce_local_service.hpp"
#include "csce_combat_journal.hpp"
static csce_pre::Room cst_pre_room;
static csce_combat::Journal cst_combat_journal;
#include "csce_interactions.hpp"
#include "csce_dynamic_world.hpp"
#include "csce_story.hpp"
#include "csce_quest_progress.hpp"
#include "csce_campaign_recovery.hpp"
#include "csce_zone_census.hpp"
#include <atomic>
#include <cmath>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include <cctype>
#include <iomanip>
#include "csce_travel.hpp"
#include "csce_campaign_gate.hpp"
#include "csce_checkpoint.hpp"
struct Player {
    std::string name, level;
    float x=0,y=0,z=0,yaw=0;
    unsigned motion=0,outfit=0;
    std::string faction="-";
    unsigned alive=1;
    csce_sync::Clock::time_point presence_at{};
    uint64_t incarnation=0;
    uint64_t dialogue_seen=0,dialogue_retired=0,scene_seen=0,scene_retired=0;
    void retire_captures(){
        dialogue_retired=dialogue_seen;
        scene_retired=scene_seen;
    }
};
struct World {
    std::mutex mutex;
    unsigned next=1, host=0;
    std::map<unsigned,Player> players;
    std::map<std::string,bool> flags;
    csce::WorldState alife;
    csce_sync::Session coop;
    csce_authority::Scope authority;
    csce_inv::Ledger inventory;
    csce_persist::Disk disk;
    csce_catalog::Campaign<csce_persist::Disk> campaign;
    csce_progress::Progress<csce_persist::Disk> progress;
    csce_shared_saves::Store<csce_persist::Disk> shared_saves;
    csce_actor_registry::Registry actor_registry;
    csce_native_transfer::Book native_give;
    csce_delivery::Journal<csce_persist::Disk> delivery;
    struct DeliveryPeer {uint64_t binding; csce_actor_registry::Clock::time_point at; bool caught_up; unsigned issued; csce_actor_registry::Clock::time_point issued_at{};};
    std::map<unsigned,DeliveryPeer> delivery_peers;
    csce_character_archive::Archive<csce_persist::Disk> characters;
    csce_campaign_recovery::Archive<csce_persist::Disk> campaign_recovery;
    std::string campaign_capture_status="NOT_ATTEMPTED";
    csce_persist::Stash stash;
    csce_inter::Store interactions;
    csce_unified::DynamicStore dynamic_world;
    csce_world_archive::Archive<csce_persist::Disk> world_archive;
    csce_story::Store story;
    csce_revision::Campaign campaign_revision;
    csce_lobby::Room lobby;
    csce_character::Store<csce_persist::Disk> character_profiles;
    csce_travel::Council travel;
    csce_dialogue::ChoiceFeed choices;
    csce_dialogue::State dialogue;
    csce_dialogue::GuestHold guest_hold;
    csce_cutscene::State cutscene;
    // Called with mutex held. Invalidate before any new actor can publish
    // the same map name, even if nobody polled during the unload.
    void retire_captures(unsigned id){
        choices.unload(id,id==host);
        if(id==host){
            for(auto& row:players)row.second.retire_captures();
            dialogue={};cutscene={};guest_hold.clear();
            checkpoint.expected=0;checkpoint.staged.clear();
        }else{
            players.at(id).retire_captures();
            if(guest_hold.owner()==id)guest_hold.clear();
        }
    }
    void leave_map(unsigned id){
        auto& p=players.at(id);
        retire_captures(id);
        dynamic_world.reservations.leave(id);
        lobby.invalidate();stash.scope_changed();teamplay.remove(id);
        if(!p.level.empty())travel.changed(id);
        story.remove(id);campaign_revision.remove(id);
        coop.remove(id);authority.remove(id);character_profiles.remove(id);
        if(id==host&&!p.level.empty()){
            alife.host_changed();cst_combat_journal.clear();
            // The old host's event log and ready votes cannot prove progress
            // in a newly loaded save, even on the same map.
            story.host_changed();campaign_revision.reset();
            inventory.clear_ground();interactions.clear();dynamic_world.clear();zone.clear();
        }
        p.level.clear();
    }
    bool campaign_guard=false;
    csce_teamplay::Store teamplay;
    csce_save_history::Checkpoint checkpoint;
    csce_unified::ZoneStore zone;
} world;
std::string designated_host;
std::atomic<unsigned> connections{0};
bool token(const std::string& s) {
    if(s.empty() || s.size()>48) return false;
    for(unsigned char c:s) if(!std::isalnum(c) && c!='_' && c!='-') return false;
    return true;
}
bool end(std::istringstream& s) { s>>std::ws; return s.eof(); }
std::string state_line(bool detailed,bool presence=false,bool replica=false,unsigned appearance=0) {
        std::ostringstream out; out.imbue(std::locale::classic()); out<<std::setprecision(7)<<"STATE "<<world.host;
        const auto now=csce_sync::Clock::now();
        for(const auto& [pid,p]:world.players) {
            // A still-open socket is not a new pose. Use the same lease
            // as PARTYREAD and the actor registry, even for legacy STATE.
            if(p.level.empty()||now<p.presence_at||now-p.presence_at>std::chrono::seconds(3))continue;
            out<<" | P "<<pid<<' '<<p.name<<' '<<p.level<<' '<<p.x<<' '<<p.y<<' '<<p.z; if(detailed) out<<' '<<p.yaw<<' '<<p.motion<<' '<<p.outfit; if(presence)out<<' '<<p.faction<<' '<<p.alive;
        if(replica){
            const auto* binding=world.actor_registry.current(pid,now);
            const bool fresh=binding&&binding->map==p.level&&binding->alive==p.alive;
            out<<' '<<(fresh?binding->binding:0)<<' '<<(fresh?binding->incarnation:0);
            if(appearance){
                csce_equipment::Presentation visual;
                if(fresh)csce_equipment::parse_presentation(binding->appearance,visual);
                out<<' '<<(appearance==2&&fresh?binding->appearance:visual.mesh);
            }
        }
        }
        for(const auto& [key,v]:world.flags) out<<" | F "<<key<<' '<<v;
        return out.str();
}
// Caller holds world.mutex: roster, map and stats are from one consistent view.
std::string party_line(unsigned self) {
    csce_party::Snapshot s;s.self=self;s.host=world.host;
    const auto now=csce_sync::Clock::now();
    for(const auto& row:world.players){
        const auto& p=row.second;
        csce_party::Member m;m.id=row.first;m.name=p.name;m.map="-";m.faction="-";
        const auto* actor=world.actor_registry.current(row.first,now);
        const bool bound=actor&&actor->map==p.level&&actor->alive==p.alive;
        if(!p.level.empty()&&now-p.presence_at<=std::chrono::seconds(3)&&
           (!world.campaign.enabled()||bound)){
            m.map=p.level;m.faction=p.faction;m.x=p.x;m.y=p.y;m.z=p.z;m.alive=p.alive;
            const auto stats=world.coop.players.find(m.id);
            const auto age=world.coop.updated.find(m.id);
            if(stats!=world.coop.players.end()&&age!=world.coop.updated.end()&&
               now-age->second<=std::chrono::seconds(4)&&stats->second.map==m.map){
                m.health=csce_party::percent(stats->second.health);
                m.power=csce_party::percent(stats->second.power);
            }
        }
        s.members.push_back(std::move(m));
    }
    return csce_party::write(s);
}
std::string process(unsigned& id, const std::string& line,const std::string& handoff={}) {
    {
        std::istringstream probe(line);std::string verb,protocol,extra;
        if(probe>>verb&&verb=="SERVERINFO"){
            if(!(probe>>protocol)||protocol!="1"||(probe>>extra))return "ERR serverinfo";
            std::lock_guard<std::mutex> status_lock(world.mutex);
            const auto h=world.players.find(world.host);
            const auto* actor=world.actor_registry.current(world.host);
            const bool live=h!=world.players.end()&&actor&&actor->map==h->second.level&&!h->second.level.empty();
            csce_browser::Info info;
            info.build=csce_browser::version;
            info.campaign=world.campaign.enabled()?world.campaign.meta().campaign:"-";
            info.host=world.campaign.enabled()?world.campaign.meta().owner:
                (h!=world.players.end()?h->second.name:"-");
            if(!csce_catalog::name_ok(info.host))info.host="-";
            info.map=live?h->second.level:"-";
            if(!csce_catalog::name_ok(info.map)||info.map=="-")info.map="-";
            info.phase=csce_catalog::phase_name(csce_catalog::phase(world.host,info.map!="-"));
            info.players=static_cast<unsigned>(world.players.size());
            info.slots=world.campaign.enabled()?world.campaign.meta().slots:csce_catalog::max_online;
            info.checkpoint=world.checkpoint.published.empty()?0:world.checkpoint.revision;
            info.disk=world.disk.fault?"fault":"ok";
            return csce_browser::encode(info);
        }
    }
    std::istringstream in(line); in.imbue(std::locale::classic()); std::string op; in>>op;
    std::lock_guard<std::mutex> lock(world.mutex);
    if(!id) {
        std::string name; if(op!="JOIN" || !(in>>name) || !end(in) || !token(name)) return "ERR expected_JOIN_name";
        if(world.players.size()>=4 || (!designated_host.empty() && !world.host && name!=designated_host && world.players.size()>=3)) return "ERR full";
        for(const auto& p:world.players) if(p.second.name==name) return "ERR duplicate_name";
        if(world.campaign.enabled()){
            const auto admission=cst_pre_room.admission(name,handoff);
            if(!admission.empty())return admission;
            const auto live_h=world.players.find(world.host);
            const auto* live_actor=world.actor_registry.current(world.host);
            const bool live_loaded=!world.disk.fault&&live_h!=world.players.end()&&live_actor&&live_actor->alive&&
                live_actor->map==live_h->second.level&&!live_h->second.level.empty()&&
                live_h->second.name==world.campaign.meta().owner;
            if(!cst_pre_room.live_context(name,world.host,
                world.checkpoint.published.empty()?0:world.checkpoint.revision,live_loaded))
                return "ERR live_changed";
            const auto result=world.campaign.join(world.next,name);
            if(!result.empty())return result;
            cst_pre_room.consume(name,handoff);
        }else if(!handoff.empty())return "ERR handoff_invalid";
        id=world.next++; world.players.emplace(id,Player{name}); world.travel.changed(id); world.inventory.join(id); world.story.joined(); if(!world.host && (designated_host.empty() || name==designated_host)) { world.host=id; }
        std::cout<<"[JOIN] "<<name<<" id="<<id<<" players="<<world.players.size()<<"/4 host="<<world.host<<std::endl;
        world.lobby.invalidate();
        return "OK JOIN "+std::to_string(id)+" "+std::to_string(world.host);
    }
    const bool attachment_pose=op=="POSEACTOR4";
    const bool appearance_pose=op=="POSEACTOR3"||attachment_pose;
    const bool replica_pose=op=="POSEACTOR2"||appearance_pose;
    const bool native_actor=op=="POSEACTOR"||replica_pose;
    const bool presence=op=="POSEPROFILE"||native_actor;
    const bool combined=op=="POSSTATE"||op=="POSESTATE"||presence;
    if(combined)op=op=="POSSTATE"?"POS":"POSE";
    if(op=="POS" || op=="POSE") {
        std::string level; float x,y,z,yaw=0; unsigned motion=0,outfit=0;
        if(!(in>>level>>x>>y>>z) || !token(level) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || std::abs(x)>100000 || std::abs(y)>100000 || std::abs(z)>100000) return "ERR invalid_position";
        if(op=="POSE" && (!(in>>yaw>>motion>>outfit)||!csce::valid_pose(yaw,motion,outfit))) return "ERR invalid_pose";
        std::string faction="-";unsigned alive=1;
        if(presence&&(!(in>>faction>>alive)||!csce::token(faction)||alive>1))return "ERR invalid_profile";
        unsigned native_id=0;uint64_t incarnation=0;
        if(native_actor&&(!(in>>native_id>>incarnation)||!csce_actor_registry::valid(native_id,incarnation)))
            return "ERR actor_identity";
        std::string appearance="-";
        if(appearance_pose&&(!(in>>appearance)||!(attachment_pose?csce_equipment::valid_presentation(appearance):csce_equipment::valid_wire(appearance))))return "ERR actor_appearance";
        if(attachment_pose){
            csce_equipment::Presentation state;
            if(!csce_equipment::parse_presentation(appearance,state)||
                (state.actor.present&&!alive&&state.actor.health))return "ERR actor_condition";
        }
        if(!end(in)) return "ERR invalid_position";
        if(native_actor&&!world.actor_registry.observe(id,world.campaign.player(id),native_id,incarnation,level,alive))
            return "ERR actor_binding";
        if(native_actor)world.actor_registry.appearance(id,appearance);
        else world.actor_registry.hide(id);
        auto& p=world.players.at(id);
        const bool changed=p.level!=level;
        const bool replaced=native_actor&&p.incarnation&&p.incarnation!=incarnation;
        if(!p.level.empty()&&(changed||replaced))world.leave_map(id);
        else if(changed||p.alive!=alive)world.travel.changed(id);
        if(changed)std::cout<<"[MAP] "<<p.name<<" -> "<<level<<std::endl;
        if(native_actor)p.incarnation=incarnation;
        p.level=level;p.x=x;p.y=y;p.z=z;p.yaw=yaw;p.motion=motion;p.outfit=outfit;
        p.faction=faction;p.alive=alive;p.presence_at=csce_sync::Clock::now();
        if(combined)return state_line(true,presence,replica_pose,appearance_pose?(attachment_pose?2u:1u):0u);
        return op=="POSE"?"OK POSE":"OK POS";
    }
    if(op=="HIDE"&&end(in)){
        world.actor_registry.hide(id);
        world.leave_map(id);
        return "OK HIDE";
    }
    if(op=="FACTIONINFO"||op=="FACTIONSTABLE"||op=="FACTIONEVENTS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="FACTIONINFO")return end(in)?registry.faction_info():"ERR faction_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c)||!csce_authority::number(a,epoch))return "ERR faction_page";
        if(op=="FACTIONEVENTS"){
            if(!end(in)||!csce_authority::number(b,offset)||!csce_authority::number(c,count)||
               !count||count>32)return "ERR faction_page";
            return registry.faction_history(epoch,offset,static_cast<unsigned>(count));
        }
        if(!(in>>d)||!end(in)||!csce_authority::number(b,revision)||!csce_authority::number(c,offset)||
           !csce_authority::number(d,count)||offset>csce_zone::row_limit||!count||count>32)
            return "ERR faction_page";
        return registry.faction_stable_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="TERRITORYINFO"||op=="TERRITORYPAGE"||op=="TERRITORYEVENTS"||op=="TERRITORYSAMPLE"||op=="FACTIONPAGE"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="TERRITORYINFO")return end(in)?registry.territory_info():"ERR territory_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c)||!csce_authority::number(a,epoch))return "ERR territory_page";
        if(op=="TERRITORYEVENTS"){
            if(!end(in)||!csce_authority::number(b,offset)||!csce_authority::number(c,count)||
               !count||count>32)return "ERR territory_page";
            return registry.territory_history(epoch,offset,static_cast<unsigned>(count));
        }
        if(!(in>>d)||!end(in)||!csce_authority::number(b,revision)||!csce_authority::number(c,offset)||
           !csce_authority::number(d,count)||offset>csce_zone::row_limit||!count||count>32)return "ERR territory_page";
        if(op=="FACTIONPAGE")return registry.faction_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        if(op=="TERRITORYSAMPLE")return registry.territory_sample(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        return registry.territory_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="SQUADINFO"||op=="SQUADPAGE"||op=="SQUADMEMBERS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="SQUADINFO")return end(in)?registry.squad_info():"ERR squad_arguments";
        std::string a,b,c,d,group;uint64_t epoch=0,revision=0,offset=0,count=0,id=0;
        if(!(in>>a>>b)||!csce_authority::number(a,epoch)||!csce_authority::number(b,revision))
            return "ERR squad_page";
        if(op=="SQUADMEMBERS"){
            if(!(in>>group)||group.size()<2||group[0]!='A'||!csce_authority::number(group.substr(1),id)||!id)
                return "ERR squad_page";
        }
        if(!(in>>c>>d)||!end(in)||!csce_authority::number(c,offset)||!csce_authority::number(d,count)||
           offset>csce_zone::row_limit||!count||count>32)return "ERR squad_page";
        if(op=="SQUADMEMBERS")return registry.squad_members(epoch,revision,id,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        return registry.squad_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="ALIFESHARED"||op=="ALIFEPAGE"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="ALIFESHARED")return end(in)?registry.shared_info():"ERR alife_query";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b>>c>>d)||!end(in)||!csce_authority::number(a,epoch)||
           !csce_authority::number(b,revision)||!csce_authority::number(c,offset)||
           !csce_authority::number(d,count)||offset>csce_zone::row_limit||
           !count||count>csce_unified::npc_page_limit)return "ERR alife_page";
        return registry.shared_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="NPCINFO"||op=="NPCPAGE"||op=="NPCEVENTS"){
        auto& registry=world.zone.registry;
        registry.expire(world.host);
        if(op=="NPCINFO")return end(in)?registry.npc_info():"ERR npc_query";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(op=="NPCPAGE"){
            if(!(in>>a>>b>>c>>d)||!end(in)||!csce_authority::number(a,epoch)||
               !csce_authority::number(b,revision)||!csce_authority::number(c,offset)||
               !csce_authority::number(d,count)||offset>csce_zone::row_limit||
               !count||count>csce_unified::npc_page_limit)return "ERR npc_page";
            return registry.npc_page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
        }
        if(!(in>>a>>b>>c)||!end(in)||!csce_authority::number(a,epoch)||
           !csce_authority::number(b,revision)||!csce_authority::number(c,count)||
           !count||count>csce_unified::npc_page_limit)return "ERR npc_page";
        return registry.npc_history(epoch,revision,static_cast<unsigned>(count));
    }
    if(op=="UAINFO"||op=="UAPAGE"||op=="UAEVENTS"){
        std::string feed;if(!(in>>feed)||(feed!="A"&&feed!="D"))return "ERR ua_feed";
        auto& registry=feed=="A"?world.zone.registry:world.dynamic_world.registry;
        registry.expire(world.host);
        if(op=="UAINFO"&&end(in))return registry.info();
        uint64_t epoch=0,revision=0;
        if(op=="UAPAGE"){
            unsigned offset=0,count=0;
            if(!(in>>epoch>>revision>>offset>>count)||!end(in))return "ERR ua_page";
            return registry.page(epoch,revision,offset,count);
        }
        if(op=="UAEVENTS"){
            uint64_t after=0;
            if(!(in>>epoch>>after)||!end(in))return "ERR ua_history";
            return registry.history(epoch,after);
        }
        return "ERR ua_query";
    }
    if(op=="LOADINFO"){
        unsigned schema=0;if(!id||!(in>>schema)||schema!=1||!end(in))return "ERR loadinfo";
        return cst_transport_metrics.read(static_cast<unsigned>(world.players.size()),
            world.campaign.enabled()?world.campaign.meta().slots:csce_catalog::max_online);
    }
    if(op=="COMBATINFO"||op=="COMBATPAGE"||op=="COMBATRECENT"){
        const auto host=world.players.find(world.host);
        if(host==world.players.end()||world.alife.expired())cst_combat_journal.clear();
        else cst_combat_journal.expire(world.host,host->second.level);
        if(host==world.players.end()||host->second.level.empty()||
           world.players.at(id).level!=host->second.level)return "ERR combat_unavailable";
        if(op=="COMBATINFO")return end(in)?cst_combat_journal.info():"ERR combat_arguments";
        if(op=="COMBATRECENT")return end(in)?cst_combat_journal.recent():"ERR combat_arguments";
        std::string a,b,c,d;uint64_t epoch=0,revision=0,after=0,count=0;
        if(!(in>>a>>b>>c>>d)||!end(in)||!csce_authority::number(a,epoch)||
           !csce_authority::number(b,revision)||!csce_authority::number(c,after)||
           !csce_authority::number(d,count)||!count||count>csce_combat::max_page)return "ERR combat_page";
        return cst_combat_journal.page(epoch,revision,after,static_cast<unsigned>(count));
    }
    if(op=="ACTORLIFE")return end(in)?world.actor_registry.lifecycle():"ERR actor_life_arguments";
    if(op=="ACTORREAD" && end(in))return world.actor_registry.snapshot();
    if(op=="WORLDBACKEND" && end(in))
        return "WORLDBACKEND 1 host_relay native_probe_available remote_actor_backend_unavailable";
    if(op=="SHAREDSAVE"){
        uint64_t story_rev=0,save_rev=0;
        if(!(in>>story_rev>>save_rev)||!end(in))return "ERR shared_save_arguments";
        return world.shared_saves.capture(id,world.host,story_rev,save_rev,world.players,world.campaign,
            world.story,world.actor_registry,world.progress,world.checkpoint.revision,world.checkpoint.published);
    }
    if(op=="SHAREDSAVESTATUS" && end(in))
        return world.shared_saves.status(world.campaign.player(id),world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="SHAREDPLAYER" && end(in))
        return world.shared_saves.own(world.campaign.player(id),world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="SHAREDSAVEHISTORY" && end(in))
        return world.shared_saves.list(world.campaign.player(id));
    if(op=="CAMPAIGNANCHOR"){
        uint64_t story_rev=0,save_rev=0;
        if(!(in>>story_rev>>save_rev)||!end(in))return "ERR anchor_arguments";
        const auto h=world.players.find(world.host);
        return world.progress.publish(id,world.host,story_rev,save_rev,world.story,
            world.checkpoint.revision,world.checkpoint.published,
            h==world.players.end()?std::string{}:h->second.level);
    }
    if(op=="CAMPAIGNBASE" && end(in))
        return world.progress.read(world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="CAMPAIGNRECOVERY" && end(in))
        return world.progress.recovery(id,world.host,world.players,world.story,
            world.checkpoint.revision,!world.checkpoint.published.empty());
    if(op=="CAMPAIGNINFO" && end(in)){
        const auto host=world.players.find(world.host);
        return world.campaign.info(world.host,host!=world.players.end()&&!host->second.level.empty(),
            world.checkpoint.published.empty()?0:world.checkpoint.revision);
    }
    if(op=="CAMPAIGNPLAYER" && end(in)){
        const auto slot=world.campaign.player(id);
        return slot?"CAMPAIGNPLAYER 1 "+std::to_string(slot):"ERR no_campaign";
    }
    if(op=="CAMPAIGNROSTER" && end(in))return world.campaign.roster();
    if(op=="PERSIST" && end(in)){
        return std::string("PERSIST ")+(world.disk.enabled?"ON":"OFF")+
            " disk="+(world.disk.fault?"fault":"ok")+
            " checkpoint="+std::to_string(world.checkpoint.published.empty()?0:world.checkpoint.revision)+
            " stash="+std::to_string(world.stash.items.size())+
            " uncertain="+std::to_string(world.stash.uncertain.size())+
            " frozen="+std::to_string(world.stash.frozen?1:0);
    }
    if(op=="DIALOGCHOICE"){
        auto& choices=world.choices;
        choices.scope(world.host);
        choices.prune([&](unsigned who){return world.players.count(who)!=0;});
        if(!id||!world.players.count(id)||line.size()>csce_dialogue::wire_limit)return "ERR dialogue_arguments";
        csce_dialogue::Choice clicked;
        if(!csce_dialogue::choice_parse(in,clicked))return "ERR dialogue_arguments";
        const auto live=[&](unsigned who,const std::string& map){
            const auto it=world.players.find(who);
            return it!=world.players.end()&&it->second.level==map;
        };
        return csce_dialogue::choice_encode(choices.exchange(id,world.players.at(id).level,clicked,live));
    }
    if(op=="DIALOGUE"||op=="DIALOGUEREAD"||op=="DIALOGUEGUEST"){
        auto& dialogue=world.dialogue;
        auto& guest_hold=world.guest_hold;
        auto& sender=world.players.at(id);
        if(!id||!world.players.count(id))return "ERR dialogue_session";
        if(line.size()>csce_dialogue::wire_limit)return "ERR dialogue_arguments";
        const auto host=world.players.find(world.host);
        if(op=="DIALOGUEREAD"){
            if(!end(in))return "ERR dialogue_arguments";
            if(host==world.players.end()||host->second.level!=world.players.at(id).level)
                return csce_dialogue::encode({});
            const auto own=dialogue.read(world.host,host->second.level);
            if(id==world.host){
                if(own.talk.active)return csce_dialogue::encode({});
                const auto requester=world.players.find(guest_hold.owner());
                if(requester==world.players.end()||requester->second.level!=host->second.level){
                    guest_hold.clear();return csce_dialogue::encode({});
                }
                return csce_dialogue::encode(guest_hold.read(world.host,host->second.level));
            }
            return csce_dialogue::encode(own);
        }
        csce_dialogue::Sample sample;
        if(!csce_dialogue::parse(in,sample))return "ERR dialogue_arguments";
        if(sample.active&&sample.map!=world.players.at(id).level)return "ERR dialogue_map";
        if(op=="DIALOGUEGUEST"){
            if(host==world.players.end()||host->second.level!=world.players.at(id).level)
                return "ERR dialogue_map";
            if(dialogue.read(world.host,host->second.level).talk.active&&sample.active)
                return "ERR dialogue_busy";
            if((sample.active&&sample.revision<=sender.dialogue_retired)||
               !guest_hold.update(id,world.host,sample))return "ERR dialogue_busy";
        }else{
            if((sample.active&&sample.revision<=sender.dialogue_retired)||
               !dialogue.update(id,world.host,sample))return "ERR dialogue_owner_or_revision";
            if(sample.active&&guest_hold.owner()){
                auto& guest=world.players.at(guest_hold.owner());
                guest.dialogue_retired=guest.dialogue_seen;
                guest_hold.clear();
            }
        }
        sender.dialogue_seen=(std::max)(sender.dialogue_seen,sample.revision);
        return "OK DIALOGUE";
    }
    if(op=="CUTSCENE"||op=="CUTSCENEREAD"){
        // process() holds the world mutex; never persist or replay this state.
        auto& cutscene=world.cutscene;
        if(!id||!world.players.count(id))return "ERR cutscene_session";
        if(line.size()>csce_cutscene::wire_limit)return "ERR cutscene_arguments";
        if(op=="CUTSCENEREAD")
            {
            if(!end(in))return "ERR cutscene_arguments";
            auto view=cutscene.read(world.host);
            const auto h=world.players.find(world.host);
            const auto local=world.players.find(id);
            if(h==world.players.end()||local==world.players.end()||
               h->second.level!=view.scene.pose.map||local->second.level!=view.scene.pose.map)
                view.scene.pose={};
            return csce_cutscene::encode(view);
        }
        csce_cutscene::Sample sample;
        if(!csce_cutscene::parse_sample(in,sample))return "ERR cutscene_arguments";
        if(!sample.pose.map.empty()&&sample.pose.map!=world.players.at(id).level)sample.pose={};
        auto& sender=world.players.at(id);
        if((sample.active&&sample.serial<=sender.scene_retired)||
           !cutscene.update(id,world.host,sample))return "ERR cutscene_owner_or_revision";
        sender.scene_seen=(std::max)(sender.scene_seen,sample.serial);
        return "OK CUTSCENE";
    }
    if(op=="FIRSTCHECKPOINT"){
        if(!world.campaign.enabled()||world.disk.fault||!id||id!=world.host)
            return "ERR host_only";
        if(!world.checkpoint.published.empty())return "ERR first_checkpoint_exists";
        std::string action;
        if(!(in>>action)||(action!="START"&&action!="PUT"&&action!="COMMIT"))
            return "ERR checkpoint";
        std::string tail;std::getline(in,tail);
        std::istringstream first(action+tail);
        return world.checkpoint.process(id,world.host,first);
    }
    if(op=="CHECKPOINT"){
        const auto reply=world.checkpoint.process(id,world.host,in);
        if(reply=="OK COMMIT"&&world.campaign.enabled()&&world.disk.enabled&&
           id==world.host&&world.players.count(id)){
            const auto now=csce_story::Clock::now();
            world.story.sweep(now);
            const auto member=world.story.members.find(id);
            world.campaign_capture_status="WAITING";
            if(member!=world.story.members.end()){
                try{
                    const auto result=world.campaign_recovery.capture(world.disk,world.campaign.meta(),
                        world.checkpoint.revision,world.checkpoint.published.size(),
                        world.checkpoint.published_checksum(),member->second,world.players.at(id).level,now);
                    world.campaign_capture_status=result=="OK STORYARCHIVE saved"?"SAVED":
                        result=="OK STORYARCHIVE unchanged"?"UNCHANGED":
                        result=="ERR story_archive_wait"?"WAITING":"ERROR";
                }catch(...){world.campaign_capture_status="ERROR";}
            }
        }
        // Never report a failed native save when only optional metadata failed.
        return reply;
    }
    if(op=="CAMPAIGNRECOVERY"&&end(in)){
        if(!world.campaign.enabled()||!world.disk.enabled||!world.campaign.player(id)||
           !world.players.count(id))return "ERR no_campaign";
        const auto now=csce_story::Clock::now();world.story.sweep(now);
        const auto member=world.story.members.find(id);
        try{
            return world.campaign_recovery.status(world.disk,world.campaign.meta(),
                world.checkpoint.revision,world.checkpoint.published.size(),
                world.checkpoint.published_checksum(),
                member==world.story.members.end()?nullptr:&member->second,
                world.players.at(id).level,now)+" "+world.campaign_capture_status;
        }catch(...){return "ERR story_archive_corrupt";}
    }
    if(op=="CAMPAIGNREAD" && end(in))
        return csce_campaign_gate::write(csce_campaign_gate::evaluate(world.story,world.host,world.players,world.campaign_guard));
    if(op=="CAMPAIGNMODE") return csce_campaign_gate::set_mode(world.campaign_guard,id,world.host,in);
    if(op=="TRAVEL"){
        const auto now=csce_travel::Clock::now();
        const bool allowed=!world.campaign_guard||
            csce_campaign_gate::evaluate(world.story,world.host,world.players,true,now).allowed();
        return world.travel.process(id,world.host,world.players,in,now,allowed);
    }
    if(op=="ZONEREAD" && end(in)) return world.zone.view(world.host);
    if(op=="ZONEPUT") return world.zone.submit(id,world.host,world.players.at(id).level,in);
    if(op=="CAMPAIGNPROGRESS"&&end(in)){
        csce_story::Snapshot snapshot;
        if(!csce_story::parse(world.story.view(world.host,(unsigned)world.players.size()),snapshot))
            return "ERR campaign_progress";
        const auto report=csce_quest::campaign(snapshot);
        return "CAMPAIGNPROGRESS 1 "+std::to_string(snapshot.revision)+" "+
            std::to_string(report.available)+" "+std::to_string(report.total)+" "+
            std::to_string(report.aligned)+" "+std::to_string(report.different)+" "+
            std::to_string(report.waiting)+" "+std::to_string(report.ready);
    }
    if(op=="STORYREAD2" && end(in)) return world.story.view(world.host,(unsigned)world.players.size(),true);
    if(op=="STORYREAD" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());
    if(op=="STORYSCAN"){
        world.campaign_revision.refresh(world.story,world.host,world.players);
        auto reply=world.story.submit(id,world.host,world.players.at(id).level,in);
        if(reply=="OK STORYSCAN")world.campaign_revision.refresh(world.story,world.host,world.players);
        return reply;
    }
    if(op=="CHARSTATUS"||op=="CHARREAD"||op=="CHARSAVE"){
        const auto slot=world.campaign.player(id);
        const uint64_t checkpoint=world.checkpoint.published.empty()?0:world.checkpoint.revision;
        if(op=="CHARSTATUS"||op=="CHARREAD"){
            if(!end(in))return "ERR character_arguments";
            return op=="CHARSTATUS"?world.character_profiles.status(slot,checkpoint):world.character_profiles.read(slot);
        }
        std::string value;uint64_t expected=0;
        if(!(in>>value)||!end(in)||!csce_authority::number(value,expected))return "ERR character_arguments";
        return world.character_profiles.capture(id,slot,expected,checkpoint,world.players,world.actor_registry,world.coop);
    }
    if(op=="CAMPAIGNSYNC"||op=="CAMPAIGNTASKS"||op=="CAMPAIGNACK"){
        world.campaign_revision.refresh(world.story,world.host,world.players);
        if(op=="CAMPAIGNSYNC"){
            if(!end(in))return "ERR campaign_sync_arguments";
            const bool saved=!world.checkpoint.published.empty();
            return world.campaign_revision.status(id,world.story,world.players,
                world.progress.status(world.checkpoint.revision,saved),saved?world.checkpoint.revision:0);
        }
        std::string a,b,c,d;uint64_t epoch=0,revision=0,offset=0,count=0;
        if(!(in>>a>>b)||!csce_authority::number(a,epoch)||!csce_authority::number(b,revision))
            return "ERR campaign_sync_arguments";
        if(op=="CAMPAIGNACK"){
            if(!end(in))return "ERR campaign_sync_arguments";
            return world.campaign_revision.ack(id,epoch,revision,world.story,world.players);
        }
        if(!(in>>c>>d)||!end(in)||!csce_authority::number(c,offset)||
            !csce_authority::number(d,count)||offset>csce_story::task_limit||!count||count>16)
            return "ERR campaign_sync_page";
        return world.campaign_revision.page(epoch,revision,static_cast<unsigned>(offset),static_cast<unsigned>(count));
    }
    if(op=="STORYREADY") return world.story.mark(id,world.host,in);
    if(op=="STORYFULLREADY") return world.story.mark(id,world.host,in,true);
    if(op=="WORLDARCHIVE"){
        std::string action,raw;uint64_t revision=0;
        if(!(in>>action))return "ERR archive_arguments";
        const auto now=csce_world_archive::Clock::now();
        const auto& save=world.checkpoint;
        if(action=="STATUS"&&end(in))return world.world_archive.status(save.revision,save.published);
        if(action=="COMPARE"&&end(in))return world.world_archive.compare(save.revision,save.published,world.host,world.zone,world.dynamic_world,now);
        if(action=="CAPTURE"&&(in>>raw)&&end(in)&&csce_authority::number(raw,revision))
            return world.world_archive.capture(id,world.host,revision,save.revision,save.published,
                world.players.at(id).level,world.zone,world.dynamic_world,now);
        return "ERR archive_arguments";
    }
    if(op=="OBJECTINFO"||op=="OBJECTRESERVE"||op=="OBJECTCANCEL"){
        auto& ledger=world.dynamic_world.reservations;
        const auto now=csce_dynamic::Clock::now();
        const auto& p=world.players.at(id);
        if(op=="OBJECTINFO")return end(in)?ledger.info(world.host,p.level,now):"ERR object_arguments";
        std::string a,b;uint64_t rev=0,object=0;
        if(!(in>>a)||!csce_authority::number(a,rev)||!rev)return "ERR object_arguments";
        if(op=="OBJECTCANCEL")return end(in)?ledger.cancel(id,rev,now):"ERR object_arguments";
        if(!(in>>b)||!end(in)||!csce_authority::number(b,object)||!object||object>65535)return "ERR object_arguments";
        const bool ready=p.alive&&!p.level.empty()&&now>=p.presence_at&&now-p.presence_at<std::chrono::seconds(3);
        return ledger.reserve(id,world.host,p.level,rev,static_cast<unsigned>(object),p.x,p.y,p.z,ready,now);
    }
    if(op=="DYNREAD" && end(in))return world.dynamic_world.view(world.host,world.players.at(id).level);
    if(op=="DYNPUT")return world.dynamic_world.submit(id,world.host,world.players.at(id).level,in);
    if(op=="INTERREAD" && end(in)) return world.interactions.view(world.host,world.players.at(id).level);
    if(op=="INTERSCAN") return world.interactions.submit(id,world.host,world.players.at(id).level,in);
    if(op=="NINVREAD" && end(in))return world.stash.view(id);
    if(op=="NINVACK"||op=="NINVFAIL")return world.stash.finish(id,op=="NINVACK",in);
    if(op=="NINVPUT"||op=="NINVTAKE"){
        const auto host=world.players.find(world.host);
        const auto& player=world.players.at(id);
        bool ready=false;
        if(host!=world.players.end()){
            const auto& h=host->second;
            const auto now=csce_sync::Clock::now();
            const float dx=player.x-h.x,dy=player.y-h.y,dz=player.z-h.z;
            ready=!player.level.empty()&&player.level==h.level&&player.alive&&h.alive&&
                now-player.presence_at<std::chrono::seconds(3)&&
                now-h.presence_at<std::chrono::seconds(3)&&dx*dx+dy*dy+dz*dz<=64.f;
        }
        return world.stash.begin(id,ready,op=="NINVPUT",in);
    }
    if(op=="NATIVESTATEREAD"){
        unsigned target=0;
        if(!(in>>target)||!target||!end(in))return "ERR native_state_request";
        return world.actor_registry.state_view(id,target);
    }
    if(op=="CHARACTERREAD"&&end(in)){
        if(!world.campaign.enabled()||!world.disk.enabled||!world.players.count(id)||
           !cst_access.authenticated(id,world.players.at(id).name))return "ERR character_archive_auth";
        try{
            return world.characters.view(world.disk,world.campaign.meta(),world.campaign.player(id),
                world.checkpoint.revision,world.checkpoint.published.size(),world.checkpoint.published_checksum());
        }catch(...){return "ERR character_archive_corrupt";}
    }
    if(op=="NATIVEINVPUT"){
        auto reply=world.actor_registry.inventory_submit(id,in);
        if(reply!="OK NATIVEINV"||!world.campaign.enabled()||!world.disk.enabled||
           world.disk.fault||world.checkpoint.published.empty()||!world.checkpoint.revision||
           !world.players.count(id))return reply;
        const auto& player=world.players.at(id);
        if(!cst_access.authenticated(id,player.name))return reply;
        const auto now=csce_actor_registry::Clock::now();
        const auto* actor=world.actor_registry.current(id,now);
        const auto* inventory=world.actor_registry.inventory_record(id,now);
        if(!actor||!inventory||!actor->alive||!actor->participant||
           actor->participant!=world.campaign.player(id)||actor->map!=player.level)return reply;
        csce_character_archive::Record record;
        record.campaign=world.campaign.meta().campaign;
        record.name=csce_catalog::canonical(player.name);record.participant=actor->participant;
        record.checkpoint=world.checkpoint.revision;
        record.checkpoint_size=world.checkpoint.published.size();
        record.checkpoint_sum=world.checkpoint.published_checksum();
        record.x=player.x;record.y=player.y;record.z=player.z;
        record.presentation=actor->appearance;record.inventory=inventory->snapshot;
        if(!csce_character_archive::valid(record))return reply;
        try{
            const auto saved=world.characters.capture(world.disk,world.campaign.meta(),std::move(record));
            if(saved.rfind("ERR ",0)==0)return saved;
        }catch(...){return "ERR character_archive_corrupt";}
        return reply;
    }
// Included in the server command handler under the world mutex.
if(op=="NATIVEGIVEWORK"||op=="NATIVEGIVERECEIPT"){
    using csce_native_inventory::number;
    unsigned native,slot,last;
    uint64_t incarnation,scope;
    if(!number(in,native,65534)||!number(in,incarnation,csce_delivery::max_scope)||
       !number(in,scope,csce_delivery::max_scope)||!number(in,slot,256)||
       !number(in,last,csce_delivery::capacity))return "ERR native_give_work";
    const auto now=csce_actor_registry::Clock::now();
    const auto* actor=world.actor_registry.current(id,now);
    const auto participant=world.campaign.player(id);
    if(!actor||!actor->alive||actor->native!=native||actor->incarnation!=incarnation||
       !participant||(slot&&slot!=participant)||(!scope&&slot)||(scope&&!slot))
        return "ERR native_give_identity";
    if(op=="NATIVEGIVERECEIPT"){
        unsigned object;
        std::string name;
        if(!scope||!last||!number(in,object,65534)||!(in>>name)||
           !csce_native_inventory::token(name)||!end(in))return "ERR native_give_receipt";
        const auto grant=world.delivery_peers.find(id);
        const auto* record=world.actor_registry.inventory_record(id,now);
        if(!record||grant==world.delivery_peers.end()||grant->second.binding!=actor->binding||
           grant->second.issued!=last)return "ERR native_give_unissued";
        if(record->at<grant->second.issued_at)return "ERR native_give_stale_inventory";
        const auto before=world.delivery.stage(last);
        const auto result=world.delivery.acknowledge(participant,scope,last,object,name,record->snapshot);
        const auto after=world.delivery.stage(last);
        if(result=="OK NATIVEGIVERECEIPT"&&after>before)
            std::cout<<"[NATIVE GIVE] serial="<<last<<" stage="<<(after==2?"delivered":"debited")<<std::endl;
        return result;
    }
    if(!end(in))return "ERR native_give_work";
    const auto result=world.delivery.work(participant,native,incarnation,scope,last);
    if(result.rfind("NATIVEGIVE",0)==0){
        csce_delivery::Work issued;
        const unsigned serial=csce_delivery::Work::decode(result,issued)?issued.serial:0;
        const auto old=world.delivery_peers.find(id);
        const auto issued_at=serial&&old!=world.delivery_peers.end()&&
            old->second.binding==actor->binding&&old->second.issued==serial?
            old->second.issued_at:now;
        world.delivery_peers[id]={actor->binding,now,result=="NATIVEGIVEIDLE",serial,issued_at};
    }
    return result;
}
    if(op=="NATIVEGIVESELECT3"||op=="NATIVEGIVESELECT2"||op=="NATIVEGIVECHECK"||op=="NATIVEGIVEREQUEST"||op=="NATIVEGIVEDECIDE"||op=="NATIVEGIVEINBOX"||op=="NATIVEGIVESELECT"){
        const auto now=csce_actor_registry::Clock::now();
        const auto nearby=[&](unsigned from,unsigned to){
        const auto sender=world.players.find(from),recipient=world.players.find(to);
        bool close=false;
        if(sender!=world.players.end()&&recipient!=world.players.end()){
            const auto& a=sender->second;const auto& b=recipient->second;
            const auto* sa=world.actor_registry.current(from,now);
            const auto* sb=world.actor_registry.current(to,now);
            const double dx=double(a.x)-b.x,dy=double(a.y)-b.y,dz=double(a.z)-b.z;
            const double d2=dx*dx+dy*dy+dz*dz;
            close=sa&&sb&&a.level==sa->map&&b.level==sb->map&&a.level==b.level&&
                now>=a.presence_at&&now>=b.presence_at&&
                now-a.presence_at<=std::chrono::seconds(3)&&now-b.presence_at<=std::chrono::seconds(3)&&
                std::isfinite(d2)&&d2<=9.0;
        }
            return close;
        };
        using csce_native_inventory::number;
        const auto ready=[&](unsigned pid,uint64_t binding){
            auto it=world.delivery_peers.find(pid);
            return it!=world.delivery_peers.end()&&it->second.binding==binding&&it->second.caught_up&&
                now>=it->second.at&&now-it->second.at<=std::chrono::seconds(4);
        };
        world.native_give.receipts(world.delivery);
        if(op=="NATIVEGIVEINBOX"){
            if(!end(in))return "ERR native_give_request";
            return world.native_give.inbox(world.actor_registry,id,nearby,now);
        }
        if(op=="NATIVEGIVEDECIDE"){
            unsigned from=0;uint64_t binding=0,nonce=0;std::string action;
            if(!number(in,from,4294967295ULL)||!number(in,binding,csce_actor_registry::max_incarnation)||
               !number(in,nonce,csce_actor_registry::max_incarnation)||!(in>>action)||!end(in))
                return "ERR native_give_request";
            return world.native_give.decide_native(world.actor_registry,id,from,binding,nonce,action,nearby,now,
                world.delivery,[&](unsigned who){return world.campaign.player(who);},ready);
        }
        if(op=="NATIVEGIVESELECT"||op=="NATIVEGIVESELECT2"||op=="NATIVEGIVESELECT3"){
            csce_give_client::Selection selection;uint64_t nonce=0;
            if(!((op=="NATIVEGIVESELECT2"||op=="NATIVEGIVESELECT3")?csce_give_client::read_native_selection(in,selection):csce_give_client::read_selection(in,selection))||
               !number(in,nonce,csce_actor_registry::max_incarnation)||!nonce||!end(in))
                return "ERR native_give_request";
            const auto* actor=world.actor_registry.current(id,now);
            const auto* source=world.actor_registry.inventory_record(id,now);
            if(!actor||!actor->alive||actor->native!=selection.native||actor->map!=selection.map||!source)
                return "ERR native_give_identity";
            const auto item=source->snapshot.items.find(selection.item);
            if(item==source->snapshot.items.end()||!(item->second==selection.observation))
                return "ERR native_give_item_changed";
            csce_native_transfer::Request request{id,selection.target,selection.item,actor->binding,selection.binding,source->revision,nonce};
            if(op=="NATIVEGIVESELECT2"||op=="NATIVEGIVESELECT3"){
                if(!world.delivery.ready())return "ERR native_give_persistence";
                if(actor->incarnation!=selection.incarnation||!ready(id,actor->binding)||
                   !ready(selection.target,selection.binding))return "ERR native_give_clients_not_ready";
                if(selection.observation.place!=3)return "ERR native_give_equipped"; // eItemPlaceRuck
                request.payload=selection.payload;
            }
            if(op=="NATIVEGIVESELECT3"){
                const auto before=world.delivery.count();
                const auto result=world.native_give.request_direct(world.actor_registry,request,nearby,now,
                    world.delivery,[&](unsigned who){return world.campaign.player(who);},ready);
                if(world.delivery.count()>before)
                    std::cout<<"[NATIVE GIVE] serial="<<world.delivery.count()<<" stage=queued section="<<selection.payload.section<<std::endl;
                return result;
            }
            return world.native_give.request(world.actor_registry,request,nearby,now);
        }
        unsigned target=0,item=0;uint64_t sender_binding=0,target_binding=0,revision=0,nonce=0;
        if(!number(in,target,4294967295ULL)||!number(in,sender_binding,csce_actor_registry::max_incarnation)||
           !number(in,target_binding,csce_actor_registry::max_incarnation)||!number(in,revision,UINT64_MAX)||
           !number(in,item,65534))return "ERR native_give_request";
        if(op=="NATIVEGIVEREQUEST"){
            if(!number(in,nonce,csce_actor_registry::max_incarnation)||!end(in))return "ERR native_give_request";
            return world.native_give.request(world.actor_registry,
                {id,target,item,sender_binding,target_binding,revision,nonce},nearby,now);
        }
        if(!end(in))return "ERR native_give_request";
        return csce_native_transfer::preview(world.actor_registry,id,target,sender_binding,target_binding,revision,item,nearby(id,target),now);
    }
    if(op=="NATIVEINVCHANGES"&&end(in)){
        const auto* row=world.actor_registry.inventory_record(id);
        if(!row)return "ERR native_inventory_unavailable";
        const auto& c=row->changes;
        return "NATIVEINVCHANGES 1 "+std::to_string(row->binding)+" "+
            std::to_string(row->revision)+" "+std::to_string(c.known)+" "+
            std::to_string(c.added)+" "+std::to_string(c.removed)+" "+
            std::to_string(c.replaced)+" "+std::to_string(c.relocated)+" "+
            std::to_string(c.condition_changed)+" "+std::to_string(c.equipment_known)+" "+
            std::to_string(c.active_changed)+" "+std::to_string(c.outfit_changed);
    }
    if(op=="NATIVEINVREAD"){
        unsigned target=0;
        if(!(in>>target)||!target||!end(in))return "ERR native_inventory_request";
        return world.actor_registry.inventory_view(id,target);
    }
    if(op=="INVREAD" && end(in)) return world.inventory.view(id);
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
    if(op=="COOPREAD" && end(in)) return world.coop.snapshot(world.host);
    if(op=="AUTHREAD"||op=="AUTHCOOP"||op=="COOPUPDATE"){
        const auto host_player=world.players.find(world.host);
        const std::string host_map=host_player==world.players.end()?std::string{}:host_player->second.level;
        world.authority.sync(world.host,host_map);
        if(op=="COOPUPDATE"){
            auto reply=world.authority.apply(world.coop,id,world.host,line,world.players.at(id).level);
            if(reply.rfind("COOP ",0)==0)world.character_profiles.observe(id,world.actor_registry);
            return reply;
        }
        if(op=="AUTHREAD"){
            if(!end(in))return "ERR auth_query";
            std::map<std::string,unsigned> occupied;
            for(const auto& row:world.players)
                if(csce_sync::token(row.second.level)&&row.second.level!="-")++occupied[row.second.level];
            return world.authority.snapshot(world.coop,occupied);
        }
        if(!world.host||id!=world.host)return "ERR host_only";
        std::string a,b,body;uint64_t epoch=0,revision=0;
        if(!(in>>a>>b)||!csce_authority::number(a,epoch)||!csce_authority::number(b,revision)||
           !std::getline(in,body))return "ERR auth_query";
        if(!world.authority.matches(epoch,revision))return "ERR auth_conflict";
        const std::string update="COOPUPDATE"+body;
        csce_sync::Player player;csce_sync::Environment env;bool has=false;
        if(!csce_sync::parse_update(update,player,env,has)||!has)return "ERR invalid_coop";
        auto reply=world.authority.apply(world.coop,id,world.host,update,world.players.at(id).level);
        if(reply.rfind("COOP ",0)==0)world.character_profiles.observe(id,world.actor_registry);
        return reply;
    }
    if(op=="TEAMSIGNAL")return world.teamplay.set(id,world.players,in);
    if(op=="TEAMPLAYREAD" && end(in)){
        const auto status=world.stash.view(id); // existing sweep/persistence path; no item transfer
        auto team=csce_teamplay::report(world.teamplay,id,world.host,world.players,world.stash);
        // Never present a writable stash if the persistent backing store is faulty.
        if(status.rfind("ERR ",0)==0)team.frozen=true;
        return csce_teamplay::write(team);
    }
    if(op=="LOBBYREAD"||op=="LOBBYREADY"||op=="LOBBYSTART"||op=="LOBBYREOPEN"){
        csce_party::Snapshot roster;
        if(!csce_party::parse(party_line(id),roster))return "ERR lobby_unavailable";
        world.lobby.sync(roster);
        if(op=="LOBBYREAD")return end(in)?csce_lobby::encode(world.lobby.view(id)):"ERR lobby_arguments";
        std::string value;uint64_t revision=0;
        if(!(in>>value)||!csce_lobby::number(value,revision))return "ERR lobby_arguments";
        auto action=op=="LOBBYSTART"?csce_lobby::Action::Start:csce_lobby::Action::Reopen;
        if(op=="LOBBYREADY"){
            std::string ready;if(!(in>>ready)||(ready!="0"&&ready!="1"))return "ERR lobby_arguments";
            action=ready=="1"?csce_lobby::Action::Ready:csce_lobby::Action::Unready;
        }
        if(!end(in))return "ERR lobby_arguments";
        return world.lobby.request(id,revision,action);
    }
    if(op=="PARTYREAD" && end(in))return party_line(id);
    if(op=="DIAG" && end(in)) {
        if(world.alife.expired())(world.alife.host_changed(),cst_combat_journal.clear());
        const auto& w=world.alife.live;
        return "DIAG host="+std::to_string(world.host)+" policy="+(designated_host.empty()?"migration":"fixed")+
            " players="+std::to_string(world.players.size())+" revision="+std::to_string(w.revision)+
            " owner="+std::to_string(w.owner)+" entities="+std::to_string(w.entities.size())+
            " staged="+std::to_string(world.alife.active?1:0);
    }
    if(op=="FLAG") {
        std::string key; int value;
        if(!(in>>key>>value) || !end(in) || !token(key) || (value!=0 && value!=1)) return "ERR invalid_flag";
        if(id!=world.host) return "ERR host_only";
        if(world.flags.size()>=64 && !world.flags.count(key)) return "ERR flag_limit";
        world.flags[key]=value!=0; return "OK FLAG";
    }
    if(op=="STATE6" && end(in))return state_line(true,true,true,2);
    if(op=="STATE5" && end(in))return state_line(true,true,true,1);
    if(op=="STATE4" && end(in))return state_line(true,true,true);
    if((op=="STATE" || op=="STATE2" || op=="STATE3") && end(in)) return state_line(op!="STATE",op=="STATE3");
    if(op=="WPACK") {
        if(line.size()>=csce::world_capacity)return "ERR pack_size";
        if(id!=world.host) return "ERR host_only";
        // WPACK replaces the complete world. Do not copy the old live
        // entities, staging area and wire cache just to discard them.
        csce::WorldState candidate;
        candidate.serial=world.alife.serial;
        std::string part, code; unsigned count=0;
        while(std::getline(in,part,'|')) {
            std::istringstream row(part); row.imbue(std::locale::classic()); row>>code;
            if(++count>csce::entity_limit+19 || (count==1 && code!="WBEGIN") || (count>1 && code=="WBEGIN") ||
                (code!="WBEGIN"&&code!="WMETA"&&code!="WENTITY"&&code!="WSQUAD"&&code!="WFACTION"&&code!="WCOMMIT")) return "ERR invalid_pack";
            if(candidate.command(id,world.host,code,row).rfind("OK ",0)!=0) return "ERR invalid_pack";
            if(code=="WCOMMIT" && in.peek()!=EOF) return "ERR invalid_pack";
        }
        if(code!="WCOMMIT"||candidate.active) return "ERR invalid_pack";
        // The detailed engine snapshot must belong to the currently published host map.
        // Old diagnostic clients may send legacy rows without a pose.
        for(const auto& row:candidate.live.entities)
            if(row.second.detail.present && row.second.level!=world.players.at(id).level) return "ERR invalid_scope";
        cst_combat_journal.observe(id,world.players.at(id).level,candidate.live.entities);
        world.alife=std::move(candidate); return "OK WPACK";
    }
    if(op=="WCOMMIT"&&id==world.host&&world.alife.active&&
       !world.alife.valid_scope(world.players.at(id).level))return "ERR invalid_scope";
    const auto result=world.alife.command(id,world.host,op,in);
    if(result=="OK WCOMMIT")
        cst_combat_journal.observe(id,world.players.at(id).level,world.alife.live.entities);
    return result;
}
void serve(Sock fd) {
    Socket sock(fd); low_latency(fd); unsigned id=0;
#ifdef _WIN32
    const DWORD cst_idle_timeout=120000;
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&cst_idle_timeout),sizeof(cst_idle_timeout));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&cst_idle_timeout),sizeof(cst_idle_timeout));
#else
    const timeval cst_idle_timeout{120,0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&cst_idle_timeout,sizeof(cst_idle_timeout));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&cst_idle_timeout,sizeof(cst_idle_timeout));
#endif
    csce_scale::Connection measured_connection(cst_transport_metrics);
    csce_lab::Connection lab_connection(cst_replication_lab);
    csce_pre::Connection pre(cst_pre_room);
    std::string verified_name,handoff_token,handoff_name;unsigned auth_failures=0; std::string line;
    try {
        BufferedLineReader reader;
        csce_netopt::Cache cache;
        bool negotiated=false,delta_negotiated=false;
        while(reader.read(fd,line,csce::wire_capacity)){
            const auto request_started=csce_scale::Clock::now();
            std::string reply;
            bool disconnect_after_reply=false;
            std::istringstream access_request(line);std::string access_verb;
            access_request>>access_verb;
            if(cst_lab_enabled){
                reply=lab_connection.request(line);
            }else if(pre.id||access_verb=="PREJOIN"||access_verb=="PRELIVE"||access_verb=="PREREAD"||access_verb=="PREREADY"||access_verb=="PRESTART"||access_verb=="PREENTER"||access_verb=="PRECOMMIT"||access_verb=="PRETICKET"||access_verb=="PREPLAN"||access_verb=="PREGET"||access_verb=="PREWAIT"||access_verb=="PRESEAL"||access_verb=="PREABORT"){
                if(id||!pre.allow()||line.size()>256){reply="ERR pre_connection";}
                else if(access_verb=="PREJOIN"||access_verb=="PRELIVE"){
                    std::string name,extra;
                    if(pre.id||!(access_request>>name)||(access_request>>extra)||!cst_access.permits(verified_name,name))
                        reply="ERR access_denied";
                    else{
                        std::lock_guard<std::mutex> lock(world.mutex);
                        if(!world.campaign.enabled()||world.disk.fault)
                            reply="ERR pre_unavailable";
                        else if(access_verb=="PRELIVE"){
                            const auto h=world.players.find(world.host);
                            const auto* actor=world.actor_registry.current(world.host);
                            const bool loaded=h!=world.players.end()&&actor&&actor->alive&&actor->map==h->second.level&&
                                !h->second.level.empty()&&h->second.name==world.campaign.meta().owner;
                            bool duplicate=false;
                            for(const auto& row:world.players)
                                if(csce_pre::canonical(row.second.name)==csce_pre::canonical(name))duplicate=true;
                            if(duplicate)reply="ERR pre_name";
                            else reply=cst_pre_room.join_live(pre.id,name,world.host,
                                world.checkpoint.published.empty()?0:world.checkpoint.revision,
                                static_cast<unsigned>(world.players.size()),loaded);
                            if(pre.id)pre.name=name;
                        }else if(!world.players.empty())reply="ERR pre_unavailable";
                        else{
                            reply=cst_pre_room.join(pre.id,name);
                            if(pre.id)pre.name=name;
                        }
                    }
                }else if(pre.id&&(access_verb=="PREREAD"||access_verb=="PREREADY"||access_verb=="PRESTART"||access_verb=="PREENTER"||access_verb=="PRECOMMIT"||access_verb=="PRETICKET"||access_verb=="PREPLAN"||access_verb=="PREGET"||access_verb=="PREWAIT"||access_verb=="PRESEAL"||access_verb=="PREABORT")){
                    if(!cst_access.permits(verified_name,pre.name)){reply="ERR access_revoked";disconnect_after_reply=true;}
                    else{
                        std::lock_guard<std::mutex> lock(world.mutex);
                        const auto live_h=world.players.find(world.host);
                        const auto* live_actor=world.actor_registry.current(world.host);
                        const bool live_loaded=world.campaign.enabled()&&!world.disk.fault&&
                            live_h!=world.players.end()&&live_actor&&live_actor->alive&&live_actor->map==live_h->second.level&&
                            !live_h->second.level.empty()&&live_h->second.name==world.campaign.meta().owner;
                        if(access_verb!="PREABORT"&&!cst_pre_room.live_context(pre.name,world.host,
                            world.checkpoint.published.empty()?0:world.checkpoint.revision,live_loaded)){
                            reply="ERR live_changed";
                        }else if(access_verb=="PREWAIT"||access_verb=="PRESEAL"){
                            std::string ticket,extra;
                            if(!(access_request>>ticket)||(access_request>>extra)||!csce_pre::ticket_ok(ticket)||
                               !world.campaign.enabled()||world.disk.fault)reply="ERR first_start_wait";
                            else if(access_verb=="PREWAIT"){
                                reply=cst_pre_room.wait_first(pre.id,pre.name,ticket)?"OK WAIT":"ERR first_start_wait";
                            }else{
                                reply=!world.checkpoint.published.empty()&&cst_pre_room.seal_first(pre.id,pre.name,ticket)?"OK SEAL":"ERR first_start_wait";
                            }
                        }else if(access_verb=="PREPLAN"){
                            std::string ticket,extra;
                            if(!(access_request>>ticket)||(access_request>>extra)||!csce_pre::ticket_ok(ticket)||
                               !cst_pre_room.authorize_transfer(pre.id,pre.name,ticket)||
                               !world.campaign.enabled()||world.disk.fault)reply="ERR campaign_plan";
                            else{
                                const auto& save=world.checkpoint;
                                csce_boot::Plan plan;
                                plan.campaign=world.campaign.meta().campaign;
                                if(!save.published.empty()){
                                    plan.revision=save.revision;plan.size=save.published.size();
                                    plan.sum=csce_boot::checksum(save.published);
                                }
                                reply=csce_boot::encode(plan);
                                if(reply.empty())reply="ERR campaign_plan";
                            }
                        }else if(access_verb=="PREGET"){
                            std::string ticket,revision,offset,extra;
                            uint64_t rev=0,pos=0;
                            const auto& save=world.checkpoint;
                            if(!(access_request>>ticket>>revision>>offset)||(access_request>>extra)||
                               !csce_pre::ticket_ok(ticket)||!cst_pre_room.authorize_transfer(pre.id,pre.name,ticket)||
                               !world.campaign.enabled()||world.disk.fault||
                               !csce_boot::number(revision,rev)||!csce_boot::number(offset,pos)||
                               !rev||rev!=save.revision||pos>=save.published.size())
                                reply="ERR campaign_chunk";
                            else reply=csce_boot::chunk_reply(save.published,static_cast<std::size_t>(pos));
                        }else reply=cst_pre_room.request(pre.id,line);
                        if(reply=="ERR pre_member")disconnect_after_reply=true;
                    }
                }else reply="ERR pre_connection";
            }else if(id&&cst_access.denied(id)){reply="ERR access_revoked";disconnect_after_reply=true;}
            else if(access_verb=="AUTH"){
                std::string name,token,extra;
                verified_name.clear();
                if(id||!(access_request>>name>>token)||(access_request>>extra)||
                    !cst_access.auth(name,token)){
                    reply="ERR access_denied";
                    disconnect_after_reply=++auth_failures>=3||id!=0;
                }else{verified_name=name;reply="OK AUTH";}
            }else if(access_verb=="ADMIN"){
                reply=cst_access.command(id,verified_name,access_request);
            }else if(access_verb=="HANDOFF"){
                std::string name,token,extra;
                handoff_token.clear();handoff_name.clear();
                if(id||!(access_request>>name>>token)||(access_request>>extra)||
                   !csce_pre::name_ok(name)||!csce_pre::ticket_ok(token)||!cst_access.permits(verified_name,name))
                    reply="ERR handoff_invalid";
                else{handoff_name=name;handoff_token=token;reply="OK HANDOFF";}
            }else if(access_verb=="JOIN"&&(cst_access.enabled()||!handoff_token.empty())){
                std::string name,extra;
                if(id||!(access_request>>name)||(access_request>>extra)||
                    !cst_access.permits(verified_name,name)){
                    reply="ERR access_denied";disconnect_after_reply=++auth_failures>=3;
                }else{
                    if(!handoff_token.empty()&&handoff_name!=name)reply="ERR handoff_invalid";
                    else reply=process(id,line,handoff_token);
                    handoff_token.clear();handoff_name.clear();
                    if(id&&reply.rfind("OK JOIN ",0)==0)cst_access.enter(id,name);
                }
            }else if(id&&(line=="NETCAPS"||line=="NETCAPS2")){
                cache.clear();negotiated=true;delta_negotiated=line=="NETCAPS2";reply=delta_negotiated?"NETCAPS 2":"NETCAPS 1";
            }else if(id&&line.rfind("NETREAD ",0)==0){
                const auto cmd=line.substr(8);const int index=csce_netopt::index(cmd);
                if(!negotiated||index<0)reply="ERR invalid_netread";
                else reply=cache.encode(index,process(id,cmd),delta_negotiated);
            }else reply=process(id,line);
            const auto processing=std::chrono::duration_cast<std::chrono::microseconds>(
                csce_scale::Clock::now()-request_started).count();
            cst_transport_metrics.request(line.size(),reply,static_cast<uint64_t>(processing));
            const bool delivered=send_line(fd,reply);
            cst_transport_metrics.transmit(reply.size(),delivered);
            if(!delivered||disconnect_after_reply)break;
        }
    } catch(...) {}
    {
        std::lock_guard<std::mutex> lock(world.mutex);
        std::string name;
        if(id&&world.players.count(id)){
            name=world.players.at(id).name;
            world.retire_captures(id);
        }
        if(id){world.dynamic_world.reservations.leave(id);world.stash.leave(id);world.teamplay.remove(id);world.travel.leave(id);world.inventory.leave(id);world.story.remove(id),world.campaign_revision.remove(id);world.story.joined();} world.coop.remove(id),world.authority.remove(id),world.character_profiles.remove(id); cst_access.leave(id); world.actor_registry.remove(id); world.delivery_peers.erase(id); world.campaign.leave(id); if(id)world.lobby.invalidate(); world.players.erase(id);
        if(id && world.host==id) {world.checkpoint.reset();  world.host=designated_host.empty()&&!world.players.empty()?world.players.begin()->first:0; (world.alife.host_changed(),cst_combat_journal.clear()); world.coop.host_changed(),world.authority.reset(); world.interactions.clear();world.dynamic_world.clear(); world.story.host_changed(),world.campaign_revision.reset();world.campaign_guard=false;world.teamplay.clear();world.zone.clear(); if(!designated_host.empty()) world.flags.clear(); }
        if(!name.empty()) std::cout<<"[LEAVE] "<<name<<" id="<<id<<" players="<<world.players.size()<<"/4 host="<<world.host<<std::endl;
    }
    --connections;
}
int main(int argc,char** argv) {
    try {
        Net net; std::string ip=argc>1?argv[1]:"127.0.0.1"; unsigned port=argc>2?std::stoul(argv[2]):27040;
        cst_lab_enabled=argc==6&&std::string(argv[4])=="--replication-lab";
        if(cst_lab_enabled){
            const auto slots=csce_lab::slots(argv[5]);
            if(std::string(argv[1])!="127.0.0.1"||!slots)
                throw std::runtime_error("Replication lab requires 127.0.0.1 and 8, 16 or 32 slots");
            cst_replication_lab.configure(slots);
        }
        const bool legacy_persistent=argc==5&&std::string(argv[4])=="--persistent";
        const bool named_campaign=(argc==6||argc==7)&&std::string(argv[4])=="--campaign";
        if(argc>4&&!legacy_persistent&&!named_campaign&&!cst_lab_enabled)
            throw std::runtime_error("Usage: cst_server [IP] [PORT] [FIXED_HOST_NAME] [--persistent | --campaign ID [SLOTS] | --replication-lab 8/16/32]");
        const std::string campaign_id=named_campaign?argv[5]:"";
        unsigned campaign_slots=csce_catalog::max_online;
        if(named_campaign&&(!csce_catalog::campaign_ok(campaign_id)||
            (argc==7&&!csce_catalog::slot_count(argv[6],campaign_slots))))
            throw std::runtime_error("Campaign ID: lowercase letters, digits, _ or -; slots 1-4");
        if(argc>3) { designated_host=argv[3]; if(!token(designated_host)) throw std::runtime_error("Invalid host name"); }
        if(!port || port>65535) throw std::runtime_error("Invalid port");
        const auto access_file=std::filesystem::path("cst_access.local");
        if(cst_lab_enabled&&std::filesystem::exists(access_file))
            throw std::runtime_error("Use an isolated directory for the replication lab");
        if(std::filesystem::exists(access_file)){
            if(!std::filesystem::is_regular_file(access_file)||std::filesystem::file_size(access_file)>65536)
                throw std::runtime_error("Invalid private access policy file");
            std::ifstream input(access_file);csce_admin::Accounts accounts;
            if(!input||!csce_admin::parse(input,accounts)||
                (!designated_host.empty()&&!accounts.count(designated_host)))
                throw std::runtime_error("Invalid private access policy or missing fixed host");
            cst_access.configure(std::move(accounts));
            std::cout<<"Private access policy enabled (unencrypted; trusted network only)"<<std::endl;
        }
        if(legacy_persistent||named_campaign){
            if(named_campaign&&!csce_catalog::name_ok(designated_host))
                throw std::runtime_error("Named campaign requires a fixed host");
            const auto directory=named_campaign?
                std::filesystem::path("cst_campaigns")/("campaign_"+campaign_id):
                std::filesystem::path("cst_persistent")/("host_"+designated_host);
            world.disk.open(directory);
            std::string owner;
            if(world.disk.load("session.cst",owner)){
                if(owner!="HOST1 "+designated_host)throw std::runtime_error("Persistent host identity mismatch");
            }else if(!world.disk.save("session.cst","HOST1 "+designated_host))
                throw std::runtime_error("Cannot initialize persistent session");
            if(named_campaign){
                world.campaign.attach(world.disk,campaign_id,designated_host,campaign_slots);
                cst_pre_room.configure(designated_host,campaign_slots);
            }
            world.stash.attach(world.disk);world.checkpoint.attach(world.disk);
            if(named_campaign){
                world.progress.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);
                world.shared_saves.attach(world.disk,world.checkpoint.revision,world.checkpoint.published);
                world.character_profiles.attach(world.disk,world.campaign);
                world.world_archive.attach(world.disk,campaign_id,designated_host);
                std::random_device random;
                const auto seed=((uint64_t(random())<<32)|random())&csce_delivery::max_scope;
                world.delivery.attach(world.disk,campaign_id,seed?seed:1);
            }
        }
        Socket listener(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)); if(listener.fd==invalid) throw std::runtime_error("socket");
        #ifndef _WIN32
        int reuse=1; setsockopt(listener.fd,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
#endif
        auto addr=endpoint(ip,port);
        if(bind(listener.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0 || listen(listener.fd,static_cast<int>(csce_admin::socket_limit))!=0) throw std::runtime_error("bind/listen");
        std::cout<<"Clear Sky: Cooperative Edition 0.79.0 | "<<ip<<":"<<port<<" | host policy: "<<(designated_host.empty()?"migration":designated_host)<<std::endl;
        if(world.campaign.enabled())std::cout<<"Named campaign: "<<campaign_id
            <<" | slots="<<campaign_slots<<" | authority=host_relay"<<std::endl;
        else if(world.disk.enabled)std::cout<<"Persistent session: cst_persistent/host_"<<designated_host
            <<" | checkpoint="<<world.checkpoint.revision<<" | native stash items="<<world.stash.items.size()
            <<" | frozen="<<world.stash.frozen<<std::endl;
#ifdef _WIN32
        csce_local_service::Control local_service;
        csce_local_service::IdleShutdown idle_shutdown;
        if(named_campaign&&csce_local_service::managed()&&!local_service.start(std::filesystem::current_path()))
            throw std::runtime_error("Cannot initialize native local server control");
#endif
        for(;;) {
#ifdef _WIN32
            if(local_service.enabled){
                {
                    std::lock_guard<std::mutex> lock(world.mutex);
                    const bool playing=!world.players.empty();
                    const bool idle=connections.load()==0&&world.players.empty()&&cst_pre_room.idle();
                    if(idle_shutdown.poll(playing,idle)){
                        std::cout<<"Native local server stopped automatically (all players left)"<<std::endl;
                        return 0;
                    }
                }
                if(local_service.requested()){
                    if(connections.load()!=0){local_service.refuse();continue;}
                    std::lock_guard<std::mutex> lock(world.mutex);
                    if(connections.load()==0&&world.players.empty()&&cst_pre_room.idle()){
                        std::cout<<"Native local server stopped (idle)"<<std::endl;
                        local_service.approve();
                        return 0;
                    }
                    local_service.refuse();
                }
                fd_set readable;FD_ZERO(&readable);FD_SET(listener.fd,&readable);
                timeval timeout{0,200000};
                const int ready=select(0,&readable,nullptr,nullptr,&timeout);
                if(ready==0)continue;
                if(ready==SOCKET_ERROR)throw std::runtime_error("Native listener select failed");
            }
#endif
            Sock fd=accept(listener.fd,nullptr,nullptr); if(fd==invalid) continue;
            if(connections.load()>=csce_admin::socket_limit) { close_sock(fd); continue; }
            ++connections;
            try { std::thread(serve,fd).detach(); } catch(...) { --connections; close_sock(fd); }
        }
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
