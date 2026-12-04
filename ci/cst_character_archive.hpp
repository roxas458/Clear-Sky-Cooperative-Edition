#pragma once
#include "cst_native_inventory.hpp"
#include "cst_player_equipment.hpp"
#include "cst_campaign_catalog.hpp"
#include <cmath>
#include <iomanip>
#include <locale>
namespace cst_character_archive {
// An observed character record, not an X-Ray save or restoration command.
struct Record {
    std::string campaign,name;
    unsigned participant=0;
    uint64_t checkpoint=0;
    float x=0,y=0,z=0;
    std::string presentation;
    cst_native_inventory::Snapshot inventory;
};
inline bool valid(const Record& r){
    cst_equipment::Presentation p;
    return cst_catalog::campaign_ok(r.campaign)&&cst_catalog::name_ok(r.name)&&
        r.name==cst_catalog::canonical(r.name)&&r.participant&&
        r.participant<=cst_catalog::max_registered&&r.checkpoint&&
        std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.z)&&
        std::abs(r.x)<=100000.f&&std::abs(r.y)<=100000.f&&std::abs(r.z)<=100000.f&&
        cst_equipment::parse_presentation(r.presentation,p)&&p.actor.present&&
        cst_native_inventory::valid(r.inventory)&&r.inventory.complete&&
        r.inventory.equipment_observed&&p.actor.items==r.inventory.total;
}
inline std::string encode(const Record& r){
    if(!valid(r))return {};
    std::ostringstream s;s.imbue(std::locale::classic());
    s<<std::setprecision(9)<<"CHARACTER1 "<<r.campaign<<' '<<r.name<<' '<<r.participant
        <<' '<<r.checkpoint<<' '<<r.x<<' '<<r.y<<' '<<r.z<<' '<<r.presentation<<' ';
    cst_native_inventory::write(s,r.inventory);
    return s.str();
}
inline bool decode(const std::string& bytes,Record& out){
    if(bytes.empty()||bytes.size()>8192)return false;
    std::istringstream s(bytes);s.imbue(std::locale::classic());
    Record r;std::string tag;
    if(!(s>>tag>>r.campaign>>r.name>>r.participant>>r.checkpoint>>r.x>>r.y>>r.z>>r.presentation)||
       tag!="CHARACTER1"||!cst_native_inventory::read(s,r.inventory)||!valid(r))return false;
    out=std::move(r);return true;
}
inline std::string filename(unsigned participant){
    return "character_"+std::to_string(participant)+".cst";
}
// Never trust a participant number supplied by a client. Callers must
// resolve it from authenticated campaign membership under the world lock.
template<class Disk> class Archive {
    std::map<unsigned,Record> cached_;
public:
    bool load(Disk& disk,const cst_catalog::Record& campaign,unsigned participant,Record& out){
        if(!participant||participant>cst_catalog::max_registered)return false;
        auto found=cached_.find(participant);
        if(found==cached_.end()){
            std::string bytes;
            if(!disk.load(filename(participant).c_str(),bytes))return false;
            Record r;
            if(!decode(bytes,r)||r.campaign!=campaign.campaign||r.participant!=participant)
                throw std::runtime_error("Invalid character archive; preserve for recovery");
            found=cached_.emplace(participant,std::move(r)).first;
        }
        const auto& r=found->second;
        auto member=campaign.players.find(r.name);
        if(r.campaign!=campaign.campaign||member==campaign.players.end()||member->second!=participant)
            throw std::runtime_error("Character archive identity mismatch");
        out=r;return true;
    }
    std::string capture(Disk& disk,const cst_catalog::Record& campaign,Record r){
        if(disk.fault||r.campaign!=campaign.campaign||!valid(r))return "ERR character_archive_invalid";
        const auto member=campaign.players.find(r.name);
        if(member==campaign.players.end()||member->second!=r.participant)return "ERR character_archive_identity";
        Record previous;
        if(load(disk,campaign,r.participant,previous)){
            // One observation per checkpoint; never overwrite it with an
            // older checkpoint or a newly loaded character in the same one.
            if(previous.checkpoint>=r.checkpoint)return "OK CHARACTER unchanged";
        }
        const auto bytes=encode(r);
        if(bytes.empty()||!disk.save(filename(r.participant).c_str(),bytes))return "ERR persistence_failed";
        cached_[r.participant]=std::move(r);return "OK CHARACTER saved";
    }
    std::string view(Disk& disk,const cst_catalog::Record& campaign,unsigned participant,uint64_t checkpoint){
        Record r;
        if(!load(disk,campaign,participant,r))return "ERR character_archive_empty";
        return std::string("CHARACTERREAD 1 ")+(r.checkpoint==checkpoint?"CURRENT ":"HISTORICAL ")+encode(r);
    }
};
}
