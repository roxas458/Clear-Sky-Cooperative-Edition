#pragma once
#include "csce_native_inventory.hpp"
#include "csce_player_equipment.hpp"
#include "csce_campaign_catalog.hpp"
#include "csce_checkpoint.hpp"
#include <stdexcept>
#include <cmath>
#include <iomanip>
#include <locale>
namespace csce_character_archive {
// An observed character record, not an X-Ray save or restoration command.
struct Record {
    std::string campaign,name;
    unsigned participant=0;
    uint64_t checkpoint=0;
    float x=0,y=0,z=0;
    std::string presentation;
    csce_native_inventory::Snapshot inventory;
    uint64_t checkpoint_size=0,checkpoint_sum=0;
};
inline bool fingerprint_present(const Record& r){return r.checkpoint_size>12&&r.checkpoint_size<=csce_checkpoint::limit;}
inline bool valid(const Record& r){
    csce_equipment::Presentation p;
    return csce_catalog::campaign_ok(r.campaign)&&csce_catalog::name_ok(r.name)&&
        r.name==csce_catalog::canonical(r.name)&&r.participant&&
        r.participant<=csce_catalog::max_registered&&r.checkpoint&&
        (fingerprint_present(r)||(!r.checkpoint_size&&!r.checkpoint_sum))&&
        std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.z)&&
        std::abs(r.x)<=100000.f&&std::abs(r.y)<=100000.f&&std::abs(r.z)<=100000.f&&
        csce_equipment::parse_presentation(r.presentation,p)&&p.actor.present&&
        csce_native_inventory::valid(r.inventory)&&r.inventory.complete&&
        r.inventory.equipment_observed&&p.actor.items==r.inventory.total;
}
inline std::string encode(const Record& r){
    if(!valid(r))return {};
    std::ostringstream s;s.imbue(std::locale::classic());
    s<<std::setprecision(9)<<(fingerprint_present(r)?"CHARACTER2 ":"CHARACTER1 ")
        <<r.campaign<<' '<<r.name<<' '<<r.participant<<' '<<r.checkpoint;
    if(fingerprint_present(r))s<<' '<<r.checkpoint_size<<' '<<r.checkpoint_sum;
    s<<' '<<r.x<<' '<<r.y<<' '<<r.z<<' '<<r.presentation<<' ';
    csce_native_inventory::write(s,r.inventory);
    return s.str();
}
inline bool decode(const std::string& bytes,Record& out){
    if(bytes.empty()||bytes.size()>8192)return false;
    std::istringstream s(bytes);s.imbue(std::locale::classic());
    Record r;std::string tag;
    if(!(s>>tag>>r.campaign>>r.name)||(tag!="CHARACTER1"&&tag!="CHARACTER2")||
       !csce_native_inventory::number(s,r.participant,csce_catalog::max_registered)||
       !csce_native_inventory::number(s,r.checkpoint,UINT64_MAX))return false;
    if(tag=="CHARACTER2"&&(!csce_native_inventory::number(s,r.checkpoint_size,csce_checkpoint::limit)||
       !csce_native_inventory::number(s,r.checkpoint_sum,UINT64_MAX)||!fingerprint_present(r)))return false;
    if(!(s>>r.x>>r.y>>r.z>>r.presentation)||!csce_native_inventory::read(s,r.inventory)||!valid(r))return false;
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
    bool load(Disk& disk,const csce_catalog::Record& campaign,unsigned participant,Record& out){
        if(!participant||participant>csce_catalog::max_registered)return false;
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
    std::string capture(Disk& disk,const csce_catalog::Record& campaign,Record r){
        if(disk.fault||r.campaign!=campaign.campaign||!valid(r)||!fingerprint_present(r))return "ERR character_archive_invalid";
        const auto member=campaign.players.find(r.name);
        if(member==campaign.players.end()||member->second!=r.participant)return "ERR character_archive_identity";
        Record previous;
        if(load(disk,campaign,r.participant,previous)){
            // One observation per checkpoint; never overwrite it with an
            // older checkpoint or a newly loaded character in the same one.
            if(previous.checkpoint>r.checkpoint)return "ERR character_archive_future";
            if(previous.checkpoint==r.checkpoint){
                if(!fingerprint_present(previous))return "ERR character_archive_unverified";
                if(previous.checkpoint_size!=r.checkpoint_size||previous.checkpoint_sum!=r.checkpoint_sum)
                    return "ERR character_archive_checkpoint_mismatch";
                return "OK CHARACTER unchanged";
            }
        }
        const auto bytes=encode(r);
        if(bytes.empty()||!disk.save(filename(r.participant).c_str(),bytes))return "ERR persistence_failed";
        cached_[r.participant]=std::move(r);return "OK CHARACTER saved";
    }
    std::string view(Disk& disk,const csce_catalog::Record& campaign,unsigned participant,
        uint64_t checkpoint,uint64_t size,uint64_t sum){
        Record r;
        if(!load(disk,campaign,participant,r))return "ERR character_archive_empty";
        const char* status="UNVERIFIED";
        if(fingerprint_present(r)&&checkpoint&&size>12&&size<=csce_checkpoint::limit){
            if(r.checkpoint>checkpoint)status="FUTURE";
            else if(r.checkpoint<checkpoint)status="HISTORICAL";
            else if(r.checkpoint_size!=size||r.checkpoint_sum!=sum)status="MISMATCH";
            else status="BOUND";
        }
        // BOUND is checkpoint association, not proof of a byte-exact actor save.
        return std::string("CHARACTERREAD 2 ")+status+" "+encode(r);
    }
};
}
