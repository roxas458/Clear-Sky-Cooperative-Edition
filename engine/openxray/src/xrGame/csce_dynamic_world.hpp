#ifndef CST_DYNAMIC_WORLD_HPP
#define CST_DYNAMIC_WORLD_HPP
#include "csce_interactions.hpp"
#include <algorithm>
#include <deque>
#include <set>
#include <utility>
namespace csce_dynamic {
using Clock=std::chrono::steady_clock;
constexpr unsigned limit=1024,event_limit=48;
constexpr size_t capacity=512u*1024u;
struct Row {
    unsigned id=0;
    std::string kind,section,name;
    uint64_t story=0;
    float x=0,y=0,z=0;
    unsigned state=0,count=0;
    float phase=0,duration=0;
    uint64_t manifest=0; // 0 = unavailable; never assume empty
};
inline bool token(const std::string& v){return csce_inter::token(v);}
inline bool bounded(float v,float a,float b){return csce_inter::bounded(v,a,b);}
inline bool end(std::istream& in){in>>std::ws;return in.eof();}
inline bool kind(const std::string& k){
    return k=="zone"||k=="door"||k=="box"||k=="artefact"||k=="ground";
}
inline bool valid(const Row& r){
    if(!r.id||r.id>65535||!kind(r.kind)||!token(r.name)||!token(r.section)||
       r.story>4294967296ULL||!bounded(r.x,-100000,100000)||
       !bounded(r.y,-100000,100000)||!bounded(r.z,-100000,100000))return false;
    if(r.kind=="zone")return r.state<=4&&!r.count&&!r.phase&&!r.duration&&!r.manifest;
    if(r.kind=="door")return r.state<=1&&!r.count&&!r.manifest&&
        bounded(r.duration,.001f,3600.f)&&bounded(r.phase,0.f,r.duration);
    if(r.kind=="box")return r.state<=7&&r.count<=65535&&!r.phase&&!r.duration;
    return !r.state&&r.count==1&&bounded(r.phase,0.f,1.f)&&!r.duration&&!r.manifest;
}
inline Row convert(const csce_inter::Object& o){
    return {o.id,o.kind,o.section,o.name,o.story,o.x,o.y,o.z,o.state,o.count,o.phase,o.duration,0};
}
inline std::string key(const Row& r){
    return r.kind+":"+r.section+":"+r.name+":"+std::to_string(r.story);
}
inline float distance2(const Row& a,const Row& b){
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return x*x+y*y+z*z;
}
inline bool moving(const Row& r){return r.kind=="ground"||r.kind=="artefact";}
inline bool compatible(const Row& a,const Row& b){
    return key(a)==key(b)&&(moving(a)||distance2(a,b)<=4.f);
}
inline uint64_t fingerprint(std::vector<std::string> sections){
    // Diagnostic only, order independent, not cryptographic or a save identity.
    std::sort(sections.begin(),sections.end());
    uint64_t h=14695981039346656037ULL;
    for(const auto& section:sections){
        if(!token(section))return 0;
        for(unsigned char c:section){h^=c;h*=1099511628211ULL;}
        h^=0xff;h*=1099511628211ULL;
    }
    return h?h:1;
}
struct World {
    std::string map="-",cycle="-",effect="-";
    bool complete=false;
    float remaining=0,factor=0;
    std::vector<Row> rows;
};
inline bool valid(const World& w){
    if(!token(w.map)||!token(w.cycle)||!token(w.effect)||w.rows.size()>limit||
       !bounded(w.remaining,0,86400)||!bounded(w.factor,0,1000)||
       (w.effect=="-"&&w.remaining!=0)||
       (w.map=="-"&&(w.complete||!w.rows.empty()||w.cycle!="-"||w.effect!="-"||w.factor!=0)))return false;
    std::set<unsigned> ids;
    for(const auto& r:w.rows)if(!valid(r)||!ids.insert(r.id).second)return false;
    return true;
}
inline void write(std::ostream& out,const World& w){
    out<<w.map<<' '<<(w.complete?1:0)<<' '<<w.cycle<<' '<<w.effect<<' '
       <<w.remaining<<' '<<w.factor<<' '<<w.rows.size();
    for(const auto& r:w.rows)out<<' '<<r.id<<' '<<r.kind<<' '<<r.section<<' '<<r.name<<' '<<r.story
        <<' '<<r.x<<' '<<r.y<<' '<<r.z<<' '<<r.state<<' '<<r.count<<' '<<r.phase<<' '<<r.duration<<' '<<r.manifest;
}
inline bool read(std::istream& in,World& output){
    World w;unsigned complete,n;
    if(!(in>>w.map>>complete>>w.cycle>>w.effect>>w.remaining>>w.factor>>n)||complete>1||n>limit)return false;
    w.complete=complete!=0;w.rows.reserve(n);
    for(unsigned i=0;i<n;++i){
        Row r;
        if(!(in>>r.id>>r.kind>>r.section>>r.name>>r.story>>r.x>>r.y>>r.z>>r.state
             >>r.count>>r.phase>>r.duration>>r.manifest)||!valid(r))return false;
        w.rows.push_back(std::move(r));
    }
    if(!valid(w))return false;
    output=std::move(w);return true;
}
inline std::string scan(const World& w){
    if(!valid(w)||w.map=="-")return {};
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"DYNPUT ";write(s,w);
    const auto text=s.str();return text.size()<capacity?text:std::string{};
}
struct Index {
    std::map<std::string,const Row*> unique;
    std::set<std::string> duplicate;
    explicit Index(const World& w){
        for(const auto& r:w.rows){
            auto k=key(r);
            if(!unique.emplace(k,&r).second)duplicate.insert(std::move(k));
        }
        for(const auto& k:duplicate)unique.erase(k);
    }
};
struct Event {uint64_t seq=0;std::string type,kind,section,name;uint64_t story=0;};
inline bool event_valid(const Event& e){
    return e.seq&&(e.type=="appeared"||e.type=="not_loaded"||e.type=="changed"||e.type=="moved")&&
        kind(e.kind)&&token(e.section)&&token(e.name)&&e.story<=4294967296ULL;
}
struct Snapshot {
    uint64_t revision=0,fx_epoch=0;
    unsigned host=0,age_ms=0;
    World world;
    std::deque<Event> events;
};
inline bool parse(const std::string& text,Snapshot& output){
    if(text.empty()||text.size()>=capacity)return false;
    std::istringstream in(text);in.imbue(std::locale::classic());
    Snapshot s;std::string tag;unsigned n;
    if(!(in>>tag>>s.revision>>s.host>>s.age_ms>>s.fx_epoch)||tag!="DYN"||s.age_ms>4000||
       !read(in,s.world)||!(in>>n)||n>event_limit||
       (!s.host&&(s.world.map!="-"||n||s.fx_epoch||s.age_ms))||
       (s.host&&s.world.map=="-")||(s.world.effect!="-"&&!s.fx_epoch))return false;
    uint64_t last=0;
    for(unsigned i=0;i<n;++i){
        Event e;
        if(!(in>>tag>>e.seq>>e.type>>e.kind>>e.section>>e.name>>e.story)||
           tag!="E"||!event_valid(e)||e.seq<=last)return false;
        last=e.seq;s.events.push_back(std::move(e));
    }
    if(!end(in))return false;
    output=std::move(s);return true;
}
inline bool differs(const Row& a,const Row& b){
    return a.state!=b.state||a.count!=b.count||
        (a.manifest&&b.manifest&&a.manifest!=b.manifest)||
        std::abs(a.phase-b.phase)>.05f||std::abs(a.duration-b.duration)>.01f;
}
struct Store {
    uint64_t revision=0,next_event=1,next_fx=0,fx_epoch=0;
    unsigned owner=0;
    World current;
    Clock::time_point at{};
    std::deque<Event> events;
    void clear(){
        if(owner)++revision;
        owner=0;current={};at={};fx_epoch=0;events.clear();
    }
    void expire(Clock::time_point now=Clock::now()){
        if(owner&&now-at>std::chrono::seconds(4))clear();
    }
    void push(const char* type,const Row& r){
        events.push_back({next_event++,type,r.kind,r.section,r.name,r.story});
        if(events.size()>event_limit)events.pop_front();
    }
    std::string submit(unsigned id,unsigned host,const std::string& map,std::istream& in){
        if(!host||id!=host)return "ERR host_only";
        World w;
        if(!read(in,w)||!end(in)||w.map=="-"||w.map!=map)return "ERR invalid_dynamic";
        expire();
        if(owner!=id||current.map!=w.map)clear();
        if(owner){
            Index previous(current),next(w);
            for(const auto& row:next.unique){
                const auto k=row.first;const auto& r=*row.second;
                auto i=previous.unique.find(k);
                if(i==previous.unique.end()){
                    if(current.complete&&w.complete&&!previous.duplicate.count(k))push("appeared",r);
                    continue;
                }
                const auto& old=*i->second;
                if(!compatible(old,r))continue;
                if(differs(old,r))push("changed",r);
                if(moving(r)&&distance2(old,r)>.25f)push("moved",r);
            }
            if(current.complete&&w.complete)for(const auto& row:previous.unique)
                if(!next.unique.count(row.first)&&!next.duplicate.count(row.first))push("not_loaded",*row.second);
        }
        // Keep a stable effect epoch across countdown updates, create a new
        // one only when an effect begins or changes in this host map scope.
        if(w.effect=="-")fx_epoch=0;
        else if(!owner||w.effect!=current.effect||!fx_epoch)fx_epoch=++next_fx;
        current=std::move(w);owner=id;at=Clock::now();++revision;
        return "OK DYNPUT";
    }
    std::string view(unsigned host,const std::string& map){
        expire();
        if(owner&&owner!=host)clear();
        const bool available=owner&&map==current.map;
        std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"DYN "<<revision;
        if(!available){s<<" 0 0 0 ";write(s,World{});s<<" 0";return s.str();}
        const auto age=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-at).count();
        s<<' '<<owner<<' '<<std::clamp<int64_t>(age,0,4000)<<' '<<fx_epoch<<' ';
        write(s,current);s<<' '<<events.size();
        for(const auto& e:events)s<<" E "<<e.seq<<' '<<e.type<<' '<<e.kind<<' '<<e.section<<' '<<e.name<<' '<<e.story;
        return s.str();
    }
};
struct Report {
    unsigned zones=0,doors=0,boxes=0,artefacts=0,ground=0;
    unsigned matched=0,different=0,ambiguous=0,missing=0,extra=0,unknown_boxes=0;
    bool complete=false;
};
inline Report compare(const World& local,const World& host){
    Report r;r.complete=local.complete&&host.complete&&local.map==host.map;
    if(local.map!=host.map)return r;
    Index a(local),b(host);
    r.ambiguous=static_cast<unsigned>(a.duplicate.size()+b.duplicate.size());
    for(const auto& o:host.rows){
        if(o.kind=="zone")++r.zones;else if(o.kind=="door")++r.doors;
        else if(o.kind=="box")++r.boxes;else if(o.kind=="artefact")++r.artefacts;else ++r.ground;
    }
    for(const auto& row:b.unique){
        auto i=a.unique.find(row.first);
        if(i==a.unique.end()){
            if(r.complete&&!a.duplicate.count(row.first))++r.missing;
            continue;
        }
        const auto& h=*row.second;const auto& l=*i->second;
        if(!compatible(h,l)){++r.ambiguous;continue;}
        ++r.matched;
        if(h.kind=="box"&&(!h.manifest||!l.manifest))++r.unknown_boxes;
        if(differs(h,l)||(moving(h)&&distance2(h,l)>.25f))++r.different;
    }
    if(r.complete)for(const auto& row:a.unique)
        if(!b.unique.count(row.first)&&!b.duplicate.count(row.first))++r.extra;
    return r;
}
// Host observations of stationary doors. Only exact, unique identities
// with unchanged host native IDs survive a short coalesced revision gap.
// A missing, moving or scripted door loses evidence immediately.
class DoorEvidence {
    unsigned owner_=0;
    uint64_t revision_=0;
    std::string map_;
    Clock::time_point at_{};
    std::map<std::string,Row> previous_,confirmed_;
    static bool eligible(const Row& r){
        return valid(r)&&r.kind=="door"&&!r.story&&!r.state&&
            r.name!="-"&&r.section!="-";
    }
    static bool same_pose(const Row& a,const Row& b){
        return eligible(a)&&eligible(b)&&a.id==b.id&&compatible(a,b)&&
            std::abs(a.phase-b.phase)<=.01f&&std::abs(a.duration-b.duration)<=.01f;
    }
public:
    void clear(){owner_=0;revision_=0;map_.clear();at_={};previous_.clear();confirmed_.clear();}
    bool observe(const Snapshot& s,const std::string& map,Clock::time_point now){
        if(!s.host||!s.revision||s.world.map!=map||map=="-"||
           s.age_ms>2000||!valid(s.world)){
            confirmed_.clear();previous_.clear();return false;
        }
        if(owner_!=s.host||map_!=map||now<at_)clear();
        // Keep the watermark even after expiry; repeated or reordered
        // reads cannot seed a new confirmation.
        if(owner_&&now-at_>std::chrono::seconds(3)){
            previous_.clear();confirmed_.clear();
        }
        if(owner_&&s.revision<=revision_)return false;
        if(owner_&&s.revision-revision_>3)previous_.clear();
        Index index(s.world);
        std::map<std::string,Row> next;
        confirmed_.clear();
        for(const auto& item:index.unique){
            const auto& row=*item.second;
            if(!eligible(row))continue;
            const auto old=previous_.find(item.first);
            if(old!=previous_.end()&&same_pose(old->second,row))
                confirmed_.emplace(item.first,row);
            next.emplace(item.first,row);
        }
        previous_=std::move(next);owner_=s.host;map_=map;revision_=s.revision;at_=now;
        return true;
    }
    bool allows(const Row& local,const Row& host,Clock::time_point now)const{
        if(!owner_||now<at_||now-at_>std::chrono::seconds(3))return false;
        const auto it=confirmed_.find(key(host));
        return it!=confirmed_.end()&&same_pose(it->second,host)&&eligible(local)&&
            compatible(local,host)&&std::abs(local.duration-host.duration)<=.01f&&
            host.phase<=local.duration&&std::abs(local.phase-host.phase)>.05f;
    }
    bool consume(const Row& local,const Row& host,Clock::time_point now){
        if(!allows(local,host,now))return false;
        confirmed_.erase(key(host));return true;
    }
};
inline float remaining_at_read(const Snapshot& s){
    return std::max(0.f,s.world.remaining-float(s.age_ms)*.001f*s.world.factor);
}
inline bool may_start_effect(const Snapshot& s,const World& local,uint64_t last_epoch){
    return s.host&&s.fx_epoch&&s.fx_epoch!=last_epoch&&s.world.map==local.map&&
        s.world.cycle!="-"&&s.world.cycle==local.cycle&&s.world.effect!="-"&&
        local.effect=="-"&&s.age_ms<=2000&&s.world.factor>0&&local.factor>0&&
        std::abs(s.world.factor-local.factor)<=.1f&&remaining_at_read(s)>5.f;
}
}
#endif
