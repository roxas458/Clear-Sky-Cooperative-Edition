#pragma once
// Durable observed quest baseline associated with a checkpoint by the host.
// It does not parse the native save or grant/complete quests.
#include "csce_story.hpp"
#include "csce_checkpoint.hpp"
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
namespace csce_progress {
struct Anchor {
    uint64_t checkpoint=0, size=0, checksum=0;
    csce_story::Journal journal;
};
inline bool known(const csce_story::Journal& j){
    if(j.map=="-"||!j.complete||!csce_story::valid(j))return false;
    for(const auto& item:j.tasks)if(item.second.goals.find('x')!=std::string::npos)return false;
    return true;
}
inline std::string encode(const Anchor& a){
    std::ostringstream s;s<<"CSTPROGRESS1 "<<a.checkpoint<<' '<<a.size<<' '<<a.checksum<<' ';
    csce_story::write(s,a.journal);return s.str();
}
inline bool decode(const std::string& data,Anchor& out){
    if(data.size()>65536)return false;
    std::istringstream in(data);std::string tag;Anchor a;
    if(!(in>>tag>>a.checkpoint>>a.size>>a.checksum)||tag!="CSTPROGRESS1"||
        !a.checkpoint||a.checkpoint==UINT64_MAX||!a.size||
        a.size>csce_checkpoint::limit||!csce_story::read(in,a.journal)||
        !csce_story::end(in)||!known(a.journal))return false;
    out=std::move(a);return true;
}
template<class Disk> class Progress {
    Disk* disk=nullptr;
    Anchor baseline;
public:
    bool enabled()const{return disk!=nullptr;}
    const Anchor& record()const{return baseline;}
    void attach(Disk& d,uint64_t rev,const std::string& save){
        if(disk)throw std::runtime_error("Campaign progress already attached");
        std::string bytes;
        if(d.load("story_anchor.cst",bytes)){
            if(!decode(bytes,baseline)||save.empty()||baseline.checkpoint>rev||
               (baseline.checkpoint==rev&&(baseline.size!=save.size()||
                  baseline.checksum!=csce_checkpoint::checksum(save))))
                throw std::runtime_error("Invalid campaign story anchor; preserve campaign files for recovery");
        }
        disk=&d;
    }
    const char* status(uint64_t revision,bool has_save)const{
        if(!enabled())return "disabled";
        if(disk->fault)return "disk_fault";
        if(!baseline.checkpoint)return "unbound";
        if(!has_save||revision!=baseline.checkpoint)return "stale";
        return "bound";
    }
    std::string publish(unsigned id,unsigned host,uint64_t expected_story,uint64_t expected_save,
        csce_story::Store& story,uint64_t save_revision,const std::string& save,const std::string& host_map){
        if(!enabled())return "ERR no_campaign";
        if(!host||id!=host)return "ERR campaign_host";
        if(disk->fault)return "ERR persistence_failed";
        story.sweep();
        if(expected_story!=story.revision)return "ERR stale_story";
        if(!expected_save||expected_save!=save_revision||save.empty())return "ERR stale_checkpoint";
        const auto h=story.members.find(host);
        if(h==story.members.end()||h->second.journal.map!=host_map||
            !known(h->second.journal))return "ERR incomplete_host_story";
        if(baseline.checkpoint==save_revision){
            // An already bound checkpoint is immutable; never silently
            // replace its reference with a later journal.
            if(!(baseline.journal==h->second.journal))return "ERR anchor_immutable";
            return "OK CAMPAIGNANCHOR "+std::to_string(save_revision);
        }
        Anchor a{save_revision,static_cast<uint64_t>(save.size()),
            csce_checkpoint::checksum(save),h->second.journal};
        if(!disk->save("story_anchor.cst",encode(a)))return "ERR persistence_failed";
        baseline=std::move(a);
        return "OK CAMPAIGNANCHOR "+std::to_string(save_revision);
    }
    std::string read(uint64_t revision,bool has_save)const{
        if(std::string(status(revision,has_save))!="bound")return "ERR anchor_unavailable";
        return "CAMPAIGNBASE 1 "+encode(baseline);
    }
    template<class Players>
    std::string recovery(unsigned self,unsigned host,const Players& players,csce_story::Store& story,
                         uint64_t revision,bool has_save)const{
        story.sweep();
        const auto state=std::string(status(revision,has_save));
        auto me=story.members.find(self),h=story.members.find(host);
        auto p=players.find(self),hp=players.find(host);
        const bool local=me!=story.members.end()&&p!=players.end()&&
            me->second.journal.map==p->second.level&&known(me->second.journal);
        const bool live=h!=story.members.end()&&hp!=players.end()&&
            h->second.journal.map==hp->second.level&&known(h->second.journal);
        const char* comparison=!local?"local_missing":!live?"host_missing":
            csce_story::full_aligned(h->second.journal,me->second.journal)?"aligned":"diverged";
        const char* anchor_match=state!="bound"?"unavailable":!local?"local_missing":
            csce_story::full_aligned(baseline.journal,me->second.journal)?"aligned":"diverged";
        return "CAMPAIGNRECOVERY 1 "+state+" "+std::to_string(has_save?revision:0)+" "+
            std::to_string(baseline.checkpoint)+" "+comparison+" "+anchor_match;
    }
};
}
