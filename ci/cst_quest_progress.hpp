#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace cst_quest {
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
// Works with cst_story::Snapshot; no additional network protocol.
template<class Snapshot> Report summarize(const Snapshot& snapshot){
    Report r;r.total=snapshot.total;
    const auto host=snapshot.members.find(snapshot.host);
    if(!snapshot.host||!r.total||host==snapshot.members.end()||snapshot.members.size()>r.total)return r;
    const auto& journal=host->second.journal;
    r.available=true;r.host_complete=journal.complete;r.focus=journal.active;
    for(const auto& item:journal.tasks){
        const auto& task=item.second;
        if(task.type!=0)continue; // main storyline only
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
// A native change can request an earlier scan, but cannot create a burst.
class ScanGate {
    std::uint64_t last_=0;
public:
    bool dirty(std::uint64_t generation)const{return generation!=last_;}
    void consumed(std::uint64_t generation){last_=generation;}
    void reset(){last_=0;}
};
}
