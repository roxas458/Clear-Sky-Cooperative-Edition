#pragma once
#include "cst_quest_progress.hpp"
#include "cst_campaign_catalog.hpp"
#include "cst_checkpoint.hpp"
#include "cst_native_inventory.hpp"
#include <stdexcept>
namespace cst_campaign_recovery {
// A checkpoint-associated host observation, not a decoded native save.
// Capture is optional and never controls native quest execution.
struct Record {
    std::string campaign,owner;
    uint64_t checkpoint=0,size=0,sum=0;
    cst_story::Journal journal;
};
inline bool valid(const Record& r){
    return cst_catalog::campaign_ok(r.campaign)&&cst_catalog::name_ok(r.owner)&&
        r.checkpoint&&r.size>12&&r.size<=cst_checkpoint::limit&&
        r.journal.map!="-"&&cst_quest::comparable(r.journal);
}
inline std::string encode(const Record& r){
    if(!valid(r))return {};
    std::ostringstream s;
    s<<"STORYARCHIVE1 "<<r.campaign<<' '<<r.owner<<' '<<r.checkpoint<<' '<<r.size<<' '<<r.sum<<'\n';
    cst_story::write(s,r.journal);
    const auto bytes=s.str();
    return bytes.size()<cst_story::capacity?bytes:std::string{};
}
inline bool decode(const std::string& bytes,Record& out){
    if(bytes.empty()||bytes.size()>=cst_story::capacity)return false;
    const auto line=bytes.find('\n');
    if(line==std::string::npos||line>256||bytes.find('\n',line+1)!=std::string::npos)return false;
    std::istringstream meta(bytes.substr(0,line)),body(bytes.substr(line+1));
    std::string tag;Record r;
    if(!(meta>>tag>>r.campaign>>r.owner)||tag!="STORYARCHIVE1"||
       !cst_native_inventory::number(meta,r.checkpoint,UINT64_MAX)||
       !cst_native_inventory::number(meta,r.size,cst_checkpoint::limit)||
       !cst_native_inventory::number(meta,r.sum,UINT64_MAX)||
       !cst_story::end(meta)||!cst_story::read(body,r.journal)||!cst_story::end(body)||!valid(r))return false;
    out=std::move(r);return true;
}
inline bool fresh(const cst_story::Member& m,const std::string& map,cst_story::Clock::time_point now){
    return now>=m.at&&now-m.at<=std::chrono::seconds(3)&&m.journal.map==map&&cst_quest::comparable(m.journal);
}
template<class Disk> class Archive {
    static bool load(Disk& disk,const cst_catalog::Record& campaign,Record& out){
        std::string bytes;
        if(!disk.load("story_archive.cst",bytes))return false;
        if(!decode(bytes,out)||out.campaign!=campaign.campaign||out.owner!=campaign.owner)
            throw std::runtime_error("Invalid campaign story archive; preserve for recovery");
        return true;
    }
public:
    std::string capture(Disk& disk,const cst_catalog::Record& campaign,uint64_t checkpoint,
        uint64_t size,uint64_t sum,const cst_story::Member& member,const std::string& map,
        cst_story::Clock::time_point now){
        if(disk.fault)return "ERR persistence_failed";
        if(!fresh(member,map,now))return "ERR story_archive_wait";
        Record r{campaign.campaign,campaign.owner,checkpoint,size,sum,member.journal};
        const auto bytes=encode(r);
        if(bytes.empty())return "ERR story_archive_invalid";
        Record previous;
        if(load(disk,campaign,previous)&&previous.checkpoint>=checkpoint)
            return previous.checkpoint==checkpoint&&previous.size==size&&previous.sum==sum?
                "OK STORYARCHIVE unchanged":"ERR story_archive_conflict";
        if(!disk.save("story_archive.cst",bytes))return "ERR persistence_failed";
        return "OK STORYARCHIVE saved";
    }
    std::string status(Disk& disk,const cst_catalog::Record& campaign,uint64_t checkpoint,
        uint64_t size,uint64_t sum,const cst_story::Member* member,const std::string& map,
        cst_story::Clock::time_point now)const{
        Record r;
        if(!load(disk,campaign,r))return "CAMPAIGNRECOVERY 1 EMPTY";
        const char* state="STALE";
        if(r.checkpoint==checkpoint&&r.size==size&&r.sum==sum){
            state="WAITING";
            if(member&&fresh(*member,map,now)){
                // Map changes are not evidence of failed quest recovery.
                state=r.journal.map!=map?"OTHER_MAP":
                    cst_quest::same_main(r.journal,member->journal)?"ALIGNED":"DIFFERENT";
            }
        }
        return "CAMPAIGNRECOVERY 1 "+std::string(state)+" "+std::to_string(r.checkpoint)+" "+r.journal.map;
    }
};
}
