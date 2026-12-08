#ifndef CST_CAMPAIGN_SYNC_HPP
#define CST_CAMPAIGN_SYNC_HPP
#include "csce_story.hpp"
#include <algorithm>
#include <set>
namespace csce_campaign_sync {
using csce_story::Journal;
using csce_story::Task;
enum class Kind { missing, extra, shape, objective, unknown };
struct Difference {Kind kind;std::string task;unsigned objective=0;char host='x',guest='x';};
struct Comparison {
    bool same_map=false,complete=false,selection=false;
    unsigned tasks_matched=0,objectives_matched=0,objectives_total=0;
    unsigned missing=0,extra=0,shape=0,objective=0,unknown=0;
    std::vector<Difference> details;
    bool aligned() const {
        return same_map&&complete&&selection&&!missing&&!extra&&!shape&&!objective&&!unknown;
    }
    void add(Kind kind,const std::string& task,unsigned index=0,char h='x',char g='x'){
        switch(kind){
            case Kind::missing:++missing;break;
            case Kind::extra:++extra;break;
            case Kind::shape:++shape;break;
            case Kind::objective:++objective;break;
            case Kind::unknown:++unknown;break;
        }
        // Keep counts complete but bound console diagnostics.
        if(details.size()<128)details.push_back({kind,task,index,h,g});
    }
};
inline Comparison compare(const Journal& host,const Journal& guest){
    Comparison out;
    out.same_map=host.map==guest.map;
    out.complete=host.complete&&guest.complete;
    out.selection=host.active==guest.active;
    for(const auto& row:host.tasks){
        const auto& id=row.first;const auto& h=row.second;
        out.objectives_total+=static_cast<unsigned>(h.goals.size());
        auto it=guest.tasks.find(id);
        if(it==guest.tasks.end()){
            if(guest.complete)out.add(Kind::missing,id);
            continue;
        }
        const auto& g=it->second;
        if(h.type!=g.type||h.goals.size()!=g.goals.size()){
            out.add(Kind::shape,id);continue;
        }
        bool identical=true;
        for(unsigned n=0;n<h.goals.size();++n){
            if(h.goals[n]=='x'||g.goals[n]=='x'){
                out.add(Kind::unknown,id,n,h.goals[n],g.goals[n]);identical=false;
            }else if(h.goals[n]!=g.goals[n]){
                out.add(Kind::objective,id,n,h.goals[n],g.goals[n]);identical=false;
            }else ++out.objectives_matched;
        }
        if(identical)++out.tasks_matched;
        if(id==host.active&&h.active!=g.active)out.selection=false;
    }
    if(host.complete)for(const auto& row:guest.tasks)
        if(!host.tasks.count(row.first))out.add(Kind::extra,row.first);
    return out;
}
struct Focus {std::string task;unsigned objective=0;};
inline bool focus(const Journal& host,const Journal& guest,Focus& out){
    // Only select a real, existing main quest with identical known state
    // and a valid in-progress objective. Never grant/complete tasks.
    if(host.map!=guest.map||host.active=="-")return false;
    auto h=host.tasks.find(host.active),g=guest.tasks.find(host.active);
    if(h==host.tasks.end()||g==guest.tasks.end())return false;
    const auto& a=h->second;const auto& b=g->second;
    if(a.type!=0||b.type!=0||a.goals!=b.goals||a.goals.empty()||
       a.goals[0]!='1'||a.goals.find('x')!=std::string::npos||
       a.active>=a.goals.size()||a.goals[a.active]!='1'||
       (a.active==0&&a.goals.size()>1))return false;
    if(guest.active==host.active&&a.active==b.active)return false;
    out={host.active,a.active};return true;
}
inline const char* label(Kind kind){
    switch(kind){
        case Kind::missing:return "missing locally";
        case Kind::extra:return "local only";
        case Kind::shape:return "different task shape";
        case Kind::objective:return "objective differs";
        case Kind::unknown:return "unknown state";
    }
    return "unknown";
}
}
#endif
