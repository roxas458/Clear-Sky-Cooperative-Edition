#ifndef CST_INTERACTIONS_HPP_INCLUDED
#define CST_INTERACTIONS_HPP_INCLUDED
#include <chrono>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <cstdint>
namespace csce_inter {
using Clock=std::chrono::steady_clock;
constexpr unsigned limit=64;
struct Object {
    unsigned id=0;
    std::string kind,section,name;
    uint64_t story=0;
    float x=0,y=0,z=0;
    unsigned state=0,count=0;
    float phase=0,duration=0;
};
inline bool token(const std::string& s){
    return !s.empty()&&s.size()<=80&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool bounded(float v,float a,float b){return std::isfinite(v)&&v>=a&&v<=b;}
inline bool valid(const Object& o){
    if(!o.id||o.id>65536||!token(o.section)||!token(o.name)||o.story>4294967296ULL||
       !bounded(o.x,-100000,100000)||!bounded(o.y,-100000,100000)||!bounded(o.z,-100000,100000))return false;
    if(o.kind=="door")return o.state<=1&&o.count==0&&bounded(o.duration,.001f,3600.f)&&bounded(o.phase,0,o.duration);
    if(o.kind=="zone")return o.state<=32&&!o.count&&o.phase==0&&o.duration==0;
    if(o.kind=="box")return o.state<=7&&o.count<=100000&&o.phase==0&&o.duration==0;
    return false;
}
inline void write(std::ostream& out,const Object& o){
    out<<o.id<<' '<<o.kind<<' '<<o.section<<' '<<o.name<<' '<<o.story<<' '<<o.x<<' '<<o.y<<' '<<o.z<<' '<<o.state<<' '<<o.count<<' '<<o.phase<<' '<<o.duration;
}
inline bool read(std::istream& in,Object& o){
    return bool(in>>o.id>>o.kind>>o.section>>o.name>>o.story>>o.x>>o.y>>o.z>>o.state>>o.count>>o.phase>>o.duration)&&valid(o);
}
inline bool same_identity(const Object& a,const Object& b){
    if(a.kind!=b.kind||a.section!=b.section||a.name!=b.name)return false;
    if((a.story||b.story)&&a.story!=b.story)return false;
    float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
    return dx*dx+dy*dy+dz*dz<=4.f;
}
inline bool may_apply(const Object& local,const Object& host){
    return local.kind=="door"&&host.kind=="door"&&valid(local)&&valid(host)&&same_identity(local,host)&&
        !local.state&&!host.state&&std::abs(local.duration-host.duration)<=.01f&&
        host.phase<=local.duration&&std::abs(local.phase-host.phase)>.05f;
}
inline std::string scan(const std::string& map,const std::vector<Object>& objects){
    if(!token(map)||objects.size()>limit)return {};
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(8)<<"INTERSCAN "<<map<<' '<<objects.size();
    for(const auto& o:objects){if(!valid(o))return {};s<<' ';write(s,o);}
    return s.str();
}
struct Snapshot {
    uint64_t revision=0;unsigned host=0;
    std::string map="-";
    std::vector<Object> objects;
};
// Confirm stable host door poses across distinct, consecutive snapshots.
 // This is an observation gate, not permission to run scripts or operate locks.
class DoorConfirmations {
    unsigned owner_=0;
    uint64_t revision_=0,high_water_=0;
    std::string scope_;
    Clock::time_point at_{};
    std::map<unsigned,Object> previous_,confirmed_;
    static bool eligible(const Object& o){
        return valid(o)&&o.kind=="door"&&!o.story&&!o.state&&o.name!="-"&&o.section!="-";
    }
    static bool agrees(const Object& a,const Object& b){
        return a.id==b.id&&same_identity(a,b)&&
            std::abs(a.duration-b.duration)<=.01f&&std::abs(a.phase-b.phase)<=.01f;
    }
public:
    void invalidate(){owner_=0;revision_=0;scope_.clear();at_={};previous_.clear();confirmed_.clear();}
    void clear(){invalidate();high_water_=0;}
    bool observe(const Snapshot& snapshot,const std::string& scope,Clock::time_point now){
        // Repeated and delayed reads cannot renew a consumed or expired grant.
        if(owner_&&(now<at_||now-at_>std::chrono::seconds(3)))invalidate();
        if(snapshot.revision<high_water_||(snapshot.revision&&snapshot.revision==high_water_))return false;
        high_water_=snapshot.revision;
        if(!snapshot.host||!snapshot.revision||snapshot.map!=scope||!token(scope)||scope=="-"||
           snapshot.objects.size()>limit){invalidate();return false;}
        if(owner_!=snapshot.host||scope_!=scope)invalidate();
        if(!owner_||snapshot.revision-revision_!=1)previous_.clear();
        std::map<unsigned,Object> next;
        confirmed_.clear();
        for(const auto& row:snapshot.objects){
            if(!eligible(row))continue;
            unsigned matches=0,ids=0;
            for(const auto& other:snapshot.objects){
                if(row.id==other.id)++ids;
                if(same_identity(row,other))++matches;
            }
            if(matches!=1||ids!=1)continue;
            const auto prior=previous_.find(row.id);
            if(prior!=previous_.end()&&agrees(prior->second,row))confirmed_.emplace(row.id,row);
            next.emplace(row.id,row);
        }
        previous_=std::move(next);owner_=snapshot.host;revision_=snapshot.revision;
        scope_=scope;at_=now;return true;
    }
    bool allows(const Object& local,const Object& host)const{
        const auto it=confirmed_.find(host.id);
        return it!=confirmed_.end()&&eligible(local)&&eligible(host)&&
            agrees(it->second,host)&&may_apply(local,host);
    }
    bool consume(const Object& local,const Object& host,Clock::time_point now){
        if(now<at_||now-at_>std::chrono::seconds(3)){invalidate();return false;}
        if(!allows(local,host))return false;
        confirmed_.erase(host.id);return true;
    }
};
inline bool read_rows(std::istream& in,unsigned n,std::vector<Object>& rows){
    if(n>limit)return false;
    std::map<unsigned,bool> ids;
    for(unsigned i=0;i<n;++i){Object o;if(!read(in,o)||!ids.emplace(o.id,true).second)return false;rows.push_back(std::move(o));}
    return bool((in>>std::ws).eof());
}
inline bool parse(const std::string& text,Snapshot& output){
    if(text.size()>16384)return false;
    Snapshot s;std::string op;unsigned n;
    std::istringstream in(text);in.imbue(std::locale::classic());
    if(!(in>>op>>s.revision>>s.host>>s.map>>n)||op!="INTER"||!token(s.map)||(!s.host&&n)||!read_rows(in,n,s.objects))return false;
    output=std::move(s);return true;
}
struct Store {
    uint64_t revision=0;
    unsigned owner=0;
    std::string map="-";
    std::vector<Object> objects;
    Clock::time_point at{};
    void clear(){if(owner){++revision;owner=0;map="-";objects.clear();at={};}}
    std::string submit(unsigned id,unsigned host,const std::string& level,std::istream& in){
        if(!host||id!=host)return "ERR host_only";
        std::string scope;unsigned n;std::vector<Object> rows;
        if(!(in>>scope>>n)||!token(scope)||scope!=level||!read_rows(in,n,rows))return "ERR invalid_interactions";
        const auto now=Clock::now();
        if(owner&&(owner!=id||map!=scope||now<at||now-at>std::chrono::seconds(4)))clear();
        owner=id;map=scope;objects=std::move(rows);at=now;++revision;return "OK INTERSCAN";
    }
    std::string view(unsigned host,const std::string& level){
        if(owner&&(owner!=host||Clock::now()-at>std::chrono::seconds(4)))clear();
        std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(8)<<"INTER "<<revision;
        if(!owner||level!=map)s<<" 0 - 0";
        else {s<<' '<<owner<<' '<<map<<' '<<objects.size();for(const auto& o:objects){s<<' ';write(s,o);}}
        return s.str();
    }
};
}
#endif
