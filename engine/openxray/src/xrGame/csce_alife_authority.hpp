#pragma once
// Policy for authoritative registry reconciliation. No native pointers, object
// creation, or deletion based on a missing or partial network snapshot.
#include "csce_zone_census.hpp"
#include <deque>
#include <limits>
#include <functional>
namespace csce_authority {
using csce_zone::Row;
using csce_zone::Census;
using csce_zone::Snapshot;
struct Index {
    std::map<std::string,const Row*> rows;
    std::set<std::string> duplicate;
    std::map<std::string,std::set<std::string>> members;
    std::map<std::string,unsigned> names;
    explicit Index(const std::vector<Row>& source) {
        for(const auto& row:source){
            const auto key=csce_zone::key(row);
            if(key.empty())continue;
            ++names[row.name];
            if(!rows.emplace(key,&row).second)duplicate.insert(key);
            if(row.kind!="squad"&&row.squad!="-")members[row.squad].insert(key);
        }
        // Native object names are registry-wide, even when section or kind
        // differs. Never authorize operations on an aliased name.
        for(const auto& item:rows)
            if(item.second->name=="unknown"||names.at(item.second->name)!=1)
                duplicate.insert(item.first);
        for(const auto& key:duplicate)rows.erase(key);
    }
    const Row* find(const std::string& k)const {
        auto i=rows.find(k);return i==rows.end()?nullptr:i->second;
    }
    bool exact_group(const Row& group,const Index& other,const Row& remote)const{
        if(group.kind!="squad"||remote.kind!="squad"||group.name!=remote.name||
           group.team!=remote.team||group.team==255||group.story||remote.story||group.members==0||
           group.members!=remote.members||!group.alive||!remote.alive||
           group.site!=remote.site)return false;
        // A shared name must also designate one unique group in each registry.
        auto count=[&](const Index& idx){
            unsigned n=0;
            for(const auto& row:idx.rows)
                if(row.second->kind=="squad"&&row.second->name==group.name)++n;
            return n;
        };
        if(!duplicate.empty()||!other.duplicate.empty()||count(*this)!=1||count(other)!=1)return false;
        auto a=members.find(group.name),b=other.members.find(remote.name);
        if(a==members.end()||b==other.members.end()||a->second!=b->second||
           a->second.size()!=group.members)return false;
        for(const auto& key:a->second){
            const auto* l=find(key);const auto* h=other.find(key);
            if(!l||!h||l->story||h->story||!l->alive||!h->alive||
               l->team!=h->team||l->team!=group.team||l->site!=h->site||
               l->level!=group.level||h->level!=remote.level||
               l->online!=group.online||h->online!=remote.online)return false;
        }
        return true;
    }
};
inline bool same_state(const Row& a,const Row& b){
    return csce_zone::key(a)==csce_zone::key(b)&&a.name==b.name&&a.level==b.level&&
        a.graph==b.graph&&a.team==b.team&&a.online==b.online&&
        a.alive==b.alive&&a.squad==b.squad&&a.site==b.site&&a.members==b.members&&
        (a.kind!="npc"||csce_detail::equal(a.appearance,b.appearance));
}
struct Event { std::string type,key; uint64_t revision=0; };
struct History {
    unsigned owner=0;uint64_t revision=0,guid0=0,guid1=0;
    uint64_t high_water=0;
    unsigned vertices=0;
    std::string scope;
    std::map<std::string,Row> last;
    std::set<std::string> confirmed;
    std::deque<Event> events;
    void clear(){*this=History{};}
    void push(const char* type,const std::string& key,uint64_t rev){
        events.push_back({type,key,rev});if(events.size()>64)events.pop_front();
    }
    // Server revisions are global within a connection generation. An
    // incomplete scan invalidates the baseline, not the revision barrier.
    void invalidate(uint64_t seen){
        const auto watermark=std::max(high_water,seen);
        clear();high_water=watermark;
    }
    bool observe(const Snapshot& snapshot){
        if(!snapshot.revision||snapshot.revision<=high_water)return false;
        if(!snapshot.owner||!snapshot.census.complete||!csce_zone::valid(snapshot.census)){
            invalidate(snapshot.revision);return false;
        }
        const auto& c=snapshot.census;
        Index index(c.rows);
        if(!index.duplicate.empty()||index.rows.size()!=c.rows.size()){
            invalidate(snapshot.revision);return false;
        }
        const bool same=owner==snapshot.owner&&scope==c.scope&&guid0==c.guid0&&guid1==c.guid1&&vertices==c.vertices;
        if(same&&snapshot.revision<=revision)return false;
        const bool contiguous=same&&snapshot.revision-revision==1;
        if(!contiguous)invalidate(snapshot.revision);
        high_water=snapshot.revision;
        std::map<std::string,Row> next;
        confirmed.clear();
        for(const auto& entry:index.rows){
            const auto& k=entry.first;const auto& r=*entry.second;
            next.emplace(k,r);
            if(!contiguous)continue;
            auto p=last.find(k);
            if(p==last.end()){push("registered",k,snapshot.revision);continue;}
            const auto& old=p->second;
            if(same_state(old,r))confirmed.insert(k);
            if(old.online!=r.online)push(r.online?"online":"offline",k,snapshot.revision);
            if(old.alive!=r.alive)push("life_changed",k,snapshot.revision);
            if(old.level!=r.level||old.graph!=r.graph)push("relocated",k,snapshot.revision);
            if(old.squad!=r.squad||old.site!=r.site||old.members!=r.members)
                push("membership_changed",k,snapshot.revision);
        }
        if(contiguous)for(const auto& row:last)
            if(!next.count(row.first)&&!index.duplicate.count(row.first))
                push("unregistered",row.first,snapshot.revision);
        owner=snapshot.owner;revision=snapshot.revision;scope=c.scope;
        guid0=c.guid0;guid1=c.guid1;vertices=c.vertices;last=std::move(next);
        return true;
    }
};
struct Report {
    unsigned matched=0,missing=0,extra=0,ambiguous=0,online_diff=0,life_diff=0;
    unsigned groups=0,groups_aligned=0,site_diff=0,registered=0,unregistered=0;
    unsigned switched=0,routed=0;
    bool complete=false;
    std::string text()const{
        return "ALife "+std::to_string(matched)+" matched / "+std::to_string(missing)+
            " missing / "+std::to_string(extra)+" extra | squads "+
            std::to_string(groups_aligned)+"/"+std::to_string(groups)+
            " | switches "+std::to_string(switched)+" routes "+std::to_string(routed)+
            (complete?"":" | partial");
    }
};
inline Report compare(const Census& local,const Census& remote,const History& history){
    Report result;
    result.complete=local.complete&&remote.complete&&csce_zone::valid(local)&&csce_zone::valid(remote)&&csce_zone::compatible(local,remote);
    if(!csce_zone::valid(local)||!csce_zone::valid(remote)||!csce_zone::compatible(local,remote))return result;
    Index a(local.rows),b(remote.rows);
    result.ambiguous=static_cast<unsigned>(a.duplicate.size()+b.duplicate.size());
    // Uncertain identity anywhere makes the complete comparison unsuitable
    // for native lifecycle changes, while matched diagnostics remain useful.
    result.complete=result.complete&&!result.ambiguous&&
        a.rows.size()==local.rows.size()&&b.rows.size()==remote.rows.size();
    for(const auto& pair:b.rows){
        const auto& h=*pair.second;auto l=a.find(pair.first);
        if(h.kind=="squad")++result.groups;
        if(!l){if(result.complete&&!a.duplicate.count(pair.first))++result.missing;continue;}
        ++result.matched;
        if(l->online!=h.online)++result.online_diff;
        if(l->alive!=h.alive)++result.life_diff;
        if(l->site!=h.site)++result.site_diff;
        if(h.kind=="squad"&&result.complete&&a.exact_group(*l,b,h))++result.groups_aligned;
    }
    if(result.complete)for(const auto& pair:a.rows)
        if(!b.find(pair.first)&&!b.duplicate.count(pair.first))++result.extra;
    for(const auto& event:history.events){
        if(event.type=="registered")++result.registered;
        if(event.type=="unregistered")++result.unregistered;
    }
    return result;
}
inline bool switch_candidate(const Row& local,const Row& host,const std::string& map){
    return !local.story&&!host.story&&local.alive&&host.alive&&
        local.level==map&&host.level==map&&local.graph==host.graph&&
        local.team==host.team&&local.team!=255&&local.name==host.name&&csce_zone::key(local)==csce_zone::key(host)&&
        local.online!=host.online&&local.squad==host.squad&&local.site==host.site;
}
// Bounded breadth-first traversal. Return one existing native graph edge,
// not a guessed destination or remote raw position.
constexpr unsigned no_hop=std::numeric_limits<unsigned>::max();
template<class Neighbors,class Allowed>
unsigned first_hop(unsigned start,unsigned goal,Neighbors neighbors,Allowed allowed,
                   unsigned budget=256,unsigned depth_limit=8){
    if(start==goal||!allowed(start)||!allowed(goal)||!budget||!depth_limit)return no_hop;
    struct Node {unsigned vertex,first,depth;};
    std::deque<Node> q{{start,no_hop,0}};
    std::set<unsigned> seen{start};
    while(!q.empty()){
        const auto n=q.front();q.pop_front();
        if(n.depth>=depth_limit)continue;
        for(unsigned v:neighbors(n.vertex)){
            if(!allowed(v)||seen.count(v))continue;
            if(seen.size()>=budget)return no_hop;
            seen.insert(v);
            const unsigned first=n.depth?n.first:v;
            if(v==goal)return first;
            q.push_back({v,first,n.depth+1});
        }
    }
    return no_hop;
}
}
