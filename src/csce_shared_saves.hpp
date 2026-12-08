#pragma once
// Durable observed participant metadata, not native character serialization.
#include "csce_campaign_progress.hpp"
#include "csce_campaign_catalog.hpp"
#include "csce_actor_registry.hpp"
#include <cmath>
#include <iomanip>
#include <locale>
#include <vector>
namespace csce_shared_saves {
struct Player {
    unsigned participant=0;
    std::string map,faction;
    float x=0,y=0,z=0,yaw=0;
    unsigned outfit=0,alive=0;
};
struct Group {
    uint64_t revision=0,size=0,checksum=0;
    std::map<unsigned,Player> players;
};
inline bool valid(const Player& p){
    auto coord=[](float v){return std::isfinite(v)&&std::abs(v)<=100000.f;};
    return p.participant&&p.participant<=csce_catalog::max_registered&&
        csce_story::token(p.map)&&p.map!="-"&&csce_story::token(p.faction)&&
        coord(p.x)&&coord(p.y)&&coord(p.z)&&std::isfinite(p.yaw)&&
        std::abs(p.yaw)<=10.f&&p.outfit<=65535&&p.alive<=1;
}
inline void write_player(std::ostream& out,const Player& p){
    out<<p.participant<<' '<<p.map<<' '<<p.faction<<' '<<p.x<<' '<<p.y<<' '
       <<p.z<<' '<<p.yaw<<' '<<p.outfit<<' '<<p.alive;
}
inline std::string encode(const std::vector<Group>& history){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"SHAREDSAVES1 "<<history.size();
    for(const auto& g:history){
        s<<' '<<g.revision<<' '<<g.size<<' '<<g.checksum<<' '<<g.players.size();
        for(const auto& row:g.players){s<<' ';write_player(s,row.second);}
    }
    return s.str();
}
inline bool decode(const std::string& bytes,std::vector<Group>& result){
    if(bytes.size()>65536)return false;
    std::istringstream in(bytes);in.imbue(std::locale::classic());
    std::string tag;unsigned n;
    if(!(in>>tag>>n)||tag!="SHAREDSAVES1"||!n||n>3)return false;
    std::vector<Group> out;
    for(unsigned i=0;i<n;++i){
        Group g;unsigned count;
        if(!(in>>g.revision>>g.size>>g.checksum>>count)||!g.revision||
           g.revision==UINT64_MAX||!g.size||g.size>csce_checkpoint::limit||
           !count||count>csce_catalog::max_online||
           (!out.empty()&&g.revision>=out.back().revision))return false;
        for(unsigned j=0;j<count;++j){
            Player p;
            if(!(in>>p.participant>>p.map>>p.faction>>p.x>>p.y>>p.z>>p.yaw>>p.outfit>>p.alive)||
               !valid(p)||!g.players.emplace(p.participant,p).second)return false;
        }
        out.push_back(std::move(g));
    }
    if(!csce_story::end(in))return false;
    result=std::move(out);return true;
}
template<class Disk> class Store {
    Disk* disk=nullptr;
    std::vector<Group> history;
public:
    bool enabled()const{return disk!=nullptr;}
    const std::vector<Group>& records()const{return history;}
    void attach(Disk& d,uint64_t revision,const std::string& save){
        if(disk)throw std::runtime_error("Shared saves already attached");
        std::string raw;
        if(d.load("shared_saves.cst",raw)){
            if(!decode(raw,history)||save.empty()||history.front().revision>revision||
                (history.front().revision==revision&&(history.front().size!=save.size()||
                    history.front().checksum!=csce_checkpoint::checksum(save))))
                throw std::runtime_error("Invalid shared save manifest; preserve campaign files");
        }
        disk=&d;
    }
    template<class Players,class Catalog>
    std::string capture(unsigned id,unsigned host,uint64_t expected_story,uint64_t expected_save,
        const Players& players,const Catalog& catalog,csce_story::Store& story,
        const csce_actor_registry::Registry& actors,const csce_progress::Progress<Disk>& progress,
        uint64_t revision,const std::string& save){
        if(!enabled())return "ERR no_campaign";
        if(!host||id!=host)return "ERR campaign_host";
        if(disk->fault)return "ERR persistence_failed";
        if(!expected_save||expected_save!=revision||save.empty())return "ERR stale_checkpoint";
        if(std::string(progress.status(revision,true))!="bound")return "ERR anchor_unavailable";
        story.sweep();
        if(expected_story!=story.revision)return "ERR stale_story";
        if(!history.empty()&&history.front().revision==revision)return "ERR shared_save_immutable";
        if(players.empty()||players.size()>csce_catalog::max_online||!players.count(host))return "ERR shared_roster";
        const auto now=csce_actor_registry::Clock::now();
        const auto& anchor=progress.record();
        Group candidate{revision,static_cast<uint64_t>(save.size()),anchor.checksum,{}};
        for(const auto& row:players){
            const auto& v=row.second;
            const auto slot=catalog.player(row.first);
            const auto* actor=actors.current(row.first,now);
            const auto member=story.members.find(row.first);
            if(!slot||!actor||actor->participant!=slot||actor->map!=v.level||
                actor->alive!=v.alive||member==story.members.end()||
                v.level!=anchor.journal.map||!csce_story::full_aligned(anchor.journal,member->second.journal))
                return "ERR shared_player_unaligned";
            Player p{slot,v.level,v.faction,v.x,v.y,v.z,v.yaw,v.outfit,v.alive};
            if(!valid(p)||!candidate.players.emplace(slot,std::move(p)).second)return "ERR shared_player_invalid";
        }
        auto next=history;next.insert(next.begin(),std::move(candidate));
        if(next.size()>3)next.resize(3);
        if(!disk->save("shared_saves.cst",encode(next)))return "ERR persistence_failed";
        history=std::move(next);
        return "OK SHAREDSAVE "+std::to_string(revision);
    }
    std::string status(unsigned participant,uint64_t revision,bool has_save)const{
        if(!enabled()||!participant)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        if(history.empty())return "SHAREDSAVESTATUS 1 empty "+std::to_string(has_save?revision:0)+" 0 0";
        const auto& g=history.front();
        return std::string("SHAREDSAVESTATUS 1 ")+(has_save&&g.revision==revision?"current":"stale")+
            " "+std::to_string(has_save?revision:0)+" "+std::to_string(g.revision)+" "+
            std::to_string(g.players.count(participant));
    }
    std::string own(unsigned participant,uint64_t revision,bool has_save)const{
        if(!enabled()||!participant)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        if(history.empty()||!has_save||history.front().revision!=revision)return "ERR shared_save_unavailable";
        auto i=history.front().players.find(participant);
        if(i==history.front().players.end())return "ERR shared_player_missing";
        std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"SHAREDPLAYER 1 "<<revision<<' ';
        write_player(s,i->second);return s.str();
    }
    std::string list(unsigned participant)const{
        if(!enabled()||!participant)return "ERR no_campaign";
        if(disk->fault)return "ERR persistence_failed";
        std::ostringstream s;s<<"SHAREDSAVEHISTORY 1 "<<history.size();
        for(const auto& g:history)s<<' '<<g.revision<<':'<<g.players.size()<<':'<<g.players.count(participant);
        return s.str();
    }
};
}
