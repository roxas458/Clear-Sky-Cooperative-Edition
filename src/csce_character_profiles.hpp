#pragma once
#include "csce_shared_saves.hpp"
#include "csce_session.hpp"
namespace csce_character {
struct Profile {
    uint64_t revision=0,checkpoint=0;
    csce_shared_saves::Player pose;
    csce_sync::Player telemetry;
};
inline std::string payload(const Profile& p){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<p.checkpoint<<' ';
    csce_shared_saves::write_player(s,p.pose);s<<' ';csce_sync::write_player(s,p.telemetry);return s.str();
}
inline std::string encode(const Profile& p){return "CHARACTER1 "+std::to_string(p.revision)+" "+payload(p);}
inline bool decode(const std::string& raw,Profile& out){
    if(raw.size()>16384)return false;
    std::istringstream in(raw);in.imbue(std::locale::classic());std::string tag;Profile p;auto& a=p.pose;
    if(!(in>>tag>>p.revision>>p.checkpoint>>a.participant>>a.map>>a.faction>>a.x>>a.y>>a.z>>a.yaw>>a.outfit>>a.alive)||
       tag!="CHARACTER1"||!p.revision||p.revision==UINT64_MAX||!csce_shared_saves::valid(a)||
       !csce_sync::read_player(in,p.telemetry)||p.telemetry.map!=a.map||!p.telemetry.complete||
       p.telemetry.task_count||p.telemetry.tasks_complete||!p.telemetry.tasks.empty())return false;
    out=std::move(p);return true;
}
template<class Disk> class Store {
    Disk* disk=nullptr;
    std::map<unsigned,Profile> profiles;
    struct Receipt {uint64_t binding;unsigned alive;};
    std::map<unsigned,Receipt> observed_binding;
    static std::string filename(unsigned slot){return "character_"+std::to_string(slot)+".cst";}
public:
    template<class Catalog> void attach(Disk& d,const Catalog& catalog){
        if(disk)throw std::runtime_error("Character store already attached");
        for(const auto& row:catalog.meta().players){
            std::string raw;Profile p;
            if(d.load(filename(row.second).c_str(),raw)){
                if(!decode(raw,p)||p.pose.participant!=row.second)
                    throw std::runtime_error("Invalid character profile; preserve campaign files");
                profiles.emplace(row.second,std::move(p));
            }
        }
        disk=&d;
    }
    void remove(unsigned id){observed_binding.erase(id);}
    void observe(unsigned id,const csce_actor_registry::Registry& actors){
        const auto* a=actors.current(id);
        if(a)observed_binding[id]={a->binding,a->alive};else remove(id);
    }
    std::string status(unsigned slot,uint64_t checkpoint)const{
        if(!disk||!slot)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        auto i=profiles.find(slot);
        if(i==profiles.end())return "CHARSTATUS 1 "+std::to_string(slot)+" 0 empty "+std::to_string(checkpoint);
        const auto& p=i->second;
        return "CHARSTATUS 1 "+std::to_string(slot)+" "+std::to_string(p.revision)+" "+
            (p.checkpoint==checkpoint?"same_checkpoint":"different_checkpoint")+" "+std::to_string(checkpoint)+
            " "+std::to_string(p.checkpoint)+" "+p.pose.map+" "+std::to_string(p.telemetry.money)+" "+
            std::to_string(p.telemetry.count)+" "+std::to_string(p.pose.alive);
    }
    std::string read(unsigned slot)const{
        if(!disk||!slot)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        auto i=profiles.find(slot);
        return i==profiles.end()?"ERR character_missing":"CHARREAD 1 "+encode(i->second);
    }
    template<class Players> std::string capture(unsigned id,unsigned slot,uint64_t expected,uint64_t checkpoint,
        const Players& players,const csce_actor_registry::Registry& actors,const csce_sync::Session& coop,
        csce_sync::Clock::time_point now=csce_sync::Clock::now()){
        if(!disk||!slot)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        auto previous=profiles.find(slot);
        const uint64_t rev=previous==profiles.end()?0:previous->second.revision;
        if(expected!=rev)return "ERR character_revision";
        const auto player=players.find(id);const auto tele=coop.players.find(id);
        const auto time=coop.updated.find(id);const auto binding=observed_binding.find(id);
        const auto* actor=actors.current(id,now);
        if(player==players.end()||!actor||actor->participant!=slot||binding==observed_binding.end()||
           (binding->second.binding!=actor->binding||binding->second.alive!=actor->alive)||tele==coop.players.end()||time==coop.updated.end()||
           now-time->second>std::chrono::seconds(3)||now<time->second||
           actor->map!=player->second.level||tele->second.map!=actor->map||
           actor->alive!=player->second.alive||!tele->second.complete)return "ERR character_observation";
        const auto& v=player->second;
        Profile p;p.revision=rev+1;p.checkpoint=checkpoint;
        p.pose={slot,v.level,v.faction,v.x,v.y,v.z,v.yaw,v.outfit,v.alive};
        p.telemetry=tele->second;p.telemetry.tasks.clear();p.telemetry.task_count=0;p.telemetry.tasks_complete=0;
        Profile verified;
        if(rev>=UINT64_MAX-1||!decode(encode(p),verified))return "ERR character_invalid";
        if(previous!=profiles.end()&&payload(previous->second)==payload(p))
            return "OK CHARSAVE "+std::to_string(rev);
        if(!disk->save(filename(slot).c_str(),encode(p)))return "ERR persistence_failed";
        profiles[slot]=std::move(p);
        return "OK CHARSAVE "+std::to_string(rev+1);
    }
};
}
