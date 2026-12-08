#pragma once
#include "csce_campaign_progress.hpp"
#include <map>
#include <sstream>
namespace csce_revision {
// Server-only, under the existing world mutex. Acknowledgements are
// advisory and never execute script callbacks, quest rewards or dialogue.
class Campaign {
    unsigned owner=0;
    uint64_t epoch=0,revision=0;
    bool available=false;
    csce_story::Journal journal;
    std::map<unsigned,uint64_t> acknowledgements;
    void invalidate(){
        if(available){available=false;++revision;}
        journal={};acknowledgements.clear();
    }
public:
    void remove(unsigned id){
        acknowledgements.erase(id);
        if(id&&id==owner)invalidate();
    }
    void reset(){invalidate();owner=0;++epoch;revision=0;}
    template<class Players>
    bool aligned(unsigned id,const csce_story::Store& story,const Players& players)const{
        auto p=players.find(id);auto m=story.members.find(id);
        return available&&p!=players.end()&&m!=story.members.end()&&
            p->second.level==m->second.journal.map&&csce_progress::known(m->second.journal)&&
            csce_story::full_aligned(journal,m->second.journal);
    }
    template<class Players>
    void refresh(csce_story::Store& story,unsigned host,const Players& players,
                 csce_story::Clock::time_point now=csce_story::Clock::now()){
        story.sweep(now);
        if(owner!=host){reset();owner=host;}
        const auto h=story.members.find(host);const auto p=players.find(host);
        if(!host||h==story.members.end()||p==players.end()||
           h->second.journal.map!=p->second.level||!csce_progress::known(h->second.journal)){
            invalidate();return;
        }
        if(!available||!(journal==h->second.journal)){
            journal=h->second.journal;available=true;++revision;acknowledgements.clear();
        }
        for(auto it=acknowledgements.begin();it!=acknowledgements.end();){
            if(!aligned(it->first,story,players))it=acknowledgements.erase(it);else ++it;
        }
    }
    template<class Players>
    std::string ack(unsigned id,uint64_t e,uint64_t r,const csce_story::Store& story,const Players& players){
        if(!available)return "ERR campaign_sync_unavailable";
        if(e!=epoch||r!=revision)return "ERR campaign_sync_revision";
        if(!aligned(id,story,players))return "ERR campaign_sync_diverged";
        acknowledgements[id]=revision;
        return "OK CAMPAIGNACK "+std::to_string(epoch)+" "+std::to_string(revision);
    }
    template<class Players>
    std::string status(unsigned self,const csce_story::Store& story,const Players& players,
                       const char* anchor,uint64_t save_revision)const{
        unsigned matched=0;
        for(const auto& p:players)if(aligned(p.first,story,players))++matched;
        const bool self_match=aligned(self,story,players);
        std::ostringstream s;
        s<<"CAMPAIGNSYNC 1 "<<epoch<<' '<<revision<<' '<<owner<<' '<<available<<' '
         <<players.size()<<' '<<matched<<' '<<acknowledgements.size()<<' '
         <<self_match<<' '<<(self_match&&acknowledgements.count(self)!=0)<<' '
         <<anchor<<' '<<save_revision;
        return s.str();
    }
    std::string page(uint64_t e,uint64_t r,unsigned offset,unsigned count)const{
        if(!available)return "ERR campaign_sync_unavailable";
        if(e!=epoch||r!=revision)return "ERR campaign_sync_revision";
        if(!count||count>16||offset>journal.tasks.size())return "ERR campaign_sync_page";
        std::ostringstream rows;unsigned i=0,n=0;
        for(const auto& item:journal.tasks){
            if(i++<offset)continue;if(n>=count)break;
            rows<<" | "<<item.first<<' '<<item.second.type<<' '<<item.second.active<<' '<<item.second.goals;
            ++n;
        }
        return "CAMPAIGNTASKS 1 "+std::to_string(epoch)+" "+std::to_string(revision)+" "+
            journal.map+" "+journal.active+" "+std::to_string(offset)+" "+std::to_string(n)+" "+
            std::to_string(journal.tasks.size())+rows.str();
    }
};
}
