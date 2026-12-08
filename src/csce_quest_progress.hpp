#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "csce_story.hpp"

namespace csce_quest {
// This is an observed journal report, not a quest execution engine.
struct Row {
    std::string id;
    char state='x';
    unsigned matched=0,different=0,unavailable=0;
    bool shared(unsigned total)const{return total&&matched==total;}
};
struct Report {
    bool available=false,host_complete=false;
    unsigned total=0,active=0,completed=0,failed=0,unknown=0,shared_completed=0;
    std::string focus="-";
    std::vector<Row> rows;
};
inline bool known(const std::string& goals){
    return !goals.empty()&&goals.find_first_not_of("012")==std::string::npos;
}
// Works with csce_story::Snapshot; no additional network protocol.
template<class Snapshot> Report summarize(const Snapshot& snapshot,unsigned type=0){
    Report r;r.total=snapshot.total;
    const auto host=snapshot.members.find(snapshot.host);
    if(!snapshot.host||!r.total||host==snapshot.members.end()||snapshot.members.size()>r.total)return r;
    const auto& journal=host->second.journal;
    r.available=true;r.host_complete=journal.complete;r.focus=journal.active;
    for(const auto& item:journal.tasks){
        const auto& task=item.second;
        if(task.type!=type)continue; // keep main and additional task reports separate
        Row row;row.id=item.first;
        row.state=task.goals.empty()?'x':task.goals[0];
        switch(row.state){case '0':++r.failed;break;case '1':++r.active;break;
            case '2':++r.completed;break;default:++r.unknown;break;}
        row.unavailable=r.total-static_cast<unsigned>(snapshot.members.size());
        for(const auto& member:snapshot.members){
            const auto& local=member.second.journal;
            const auto other=local.tasks.find(item.first);
            if(!journal.complete||!local.complete||local.map!=journal.map||!known(task.goals)||
               (other!=local.tasks.end()&&!known(other->second.goals))){++row.unavailable;continue;}
            if(other==local.tasks.end()||other->second.type!=task.type||other->second.goals!=task.goals)
                ++row.different;
            else ++row.matched; // objective selection is not quest completion
        }
        if(row.state=='2'&&row.shared(r.total))++r.shared_completed;
        r.rows.push_back(row);
    }
    return r;
}
// Campaign readiness is observational. Selection and optional side quests
// are deliberately separate from shared main-story progression.
struct CampaignReport {
    unsigned total=0,aligned=0,different=0,waiting=0,ready=0;
    bool available=false;
    bool synchronized()const{return available&&total&&aligned==total;}
};
inline bool comparable(const csce_story::Journal& j){
    if(!j.complete||!j.flags_observed||!j.flags_complete||!csce_story::valid(j))return false;
    for(const auto& item:j.tasks)if(item.second.type==0&&!known(item.second.goals))return false;
    return true;
}
inline bool same_main(const csce_story::Journal& host,const csce_story::Journal& guest){
    if(host.map!=guest.map||host.flags!=guest.flags)return false;
    for(const auto& row:host.tasks)if(row.second.type==0){
        const auto it=guest.tasks.find(row.first);
        if(it==guest.tasks.end()||it->second.type!=0||it->second.goals!=row.second.goals)return false;
    }
    for(const auto& row:guest.tasks)if(row.second.type==0){
        const auto it=host.tasks.find(row.first);
        if(it==host.tasks.end()||it->second.type!=0)return false;
    }
    return true;
}
inline CampaignReport campaign(const csce_story::Snapshot& snapshot){
    CampaignReport r;r.total=snapshot.total;r.waiting=r.total;
    const auto host=snapshot.members.find(snapshot.host);
    if(!snapshot.host||!r.total||r.total>4||snapshot.members.size()>r.total||
       host==snapshot.members.end()||!comparable(host->second.journal))return r;
    r.available=true;
    for(const auto& item:snapshot.members){
        const auto& member=item.second;
        if(!comparable(member.journal)||member.journal.map!=host->second.journal.map)continue;
        --r.waiting;
        if(same_main(host->second.journal,member.journal)){
            ++r.aligned;
            if(member.ready&&csce_story::full_aligned(host->second.journal,member.journal))++r.ready;
        }else ++r.different;
    }
    return r;
}
inline std::string campaign_notice(const CampaignReport& r){
    if(!r.available)return "Campaign: waiting for complete host journal and flags";
    return "Campaign: "+std::to_string(r.aligned)+"/"+std::to_string(r.total)+
        " aligned | differs "+std::to_string(r.different)+" | waiting "+std::to_string(r.waiting)+
        " | full ready "+std::to_string(r.ready);
}
// Local reconciliation is observational: no absence-based task creation.
struct Differences {
    bool available=false;
    unsigned missing=0,guest_only=0,shape=0,stage=0,matched=0;
};
inline Differences differences(const csce_story::Journal& host,const csce_story::Journal& guest,unsigned type=0){
    Differences r;
    if(!comparable(host)||!comparable(guest)||host.map!=guest.map)return r;
    r.available=true;
    for(const auto& row:host.tasks){
        if(row.second.type!=type)continue;
        const auto other=guest.tasks.find(row.first);
        if(other==guest.tasks.end()){++r.missing;continue;}
        if(other->second.type!=row.second.type||other->second.goals.size()!=row.second.goals.size()){
            ++r.shape;continue;
        }
        if(other->second.goals!=row.second.goals)++r.stage;
        else ++r.matched;
    }
    for(const auto& row:guest.tasks)if(row.second.type==type&&!host.tasks.count(row.first))++r.guest_only;
    return r;
}
inline std::string differences_notice(const Differences& r){
    if(!r.available)return "Quest reconciliation: unavailable";
    return "Quest reconciliation: missing "+std::to_string(r.missing)+
        " | guest only "+std::to_string(r.guest_only)+" | definition "+std::to_string(r.shape)+
        " | stage "+std::to_string(r.stage)+" | matched "+std::to_string(r.matched);
}
// Report objective divergences even if the global info census is partial.
// This is read-only and cannot grant a transition.
inline std::vector<std::string> task_diagnostics(const csce_story::Journal& host,const csce_story::Journal& guest){
    std::vector<std::string> rows;
    if(!host.complete||!guest.complete||host.map!=guest.map)return rows;
    for(const auto& item:host.tasks){
        const auto& task=item.second;
        if(task.type>1||!known(task.goals))continue;
        const auto other=guest.tasks.find(item.first);
        if(other!=guest.tasks.end()&&other->second.type==task.type&&other->second.goals==task.goals)continue;
        rows.push_back(item.first+" type="+std::to_string(task.type)+" host="+task.goals+
            " guest="+(other==guest.tasks.end()?"missing":other->second.goals));
        if(rows.size()>=8)break;
    }
    return rows;
}
// A native change can request an earlier scan, but cannot create a burst.
class ScanGate {
    std::uint64_t last_=0;
public:
    bool dirty(std::uint64_t generation)const{return generation!=last_;}
    void consumed(std::uint64_t generation){last_=generation;}
    void reset(){last_=0;}
};
}
