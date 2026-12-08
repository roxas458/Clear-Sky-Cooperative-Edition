#ifndef CST_ZONE_CENSUS_HPP
#define CST_ZONE_CENSUS_HPP
#include "csce_npc_detail.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <sstream>
#include <vector>
#include <utility>
namespace csce_zone {
using Clock=std::chrono::steady_clock;
constexpr unsigned row_limit=8192, area_limit=512;
constexpr size_t capacity=4u*1024u*1024u;
inline bool token(const std::string& s){return !s.empty()&&s.size()<=80&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;}
inline bool end(std::istream& s){return bool((s>>std::ws).eof());}
struct Area {
    std::string level;
    unsigned team=0,live=0,online=0,dead=0,groups=0;
};
struct Row {
    std::string kind,section,name,level,site="-",squad="-";
    uint64_t story=0;
    unsigned graph=0,team=0,online=0,alive=0,members=0,free_movement=0;
    csce_detail::Detail appearance={};
    int native_community=-1;
    unsigned native_task=0;
};
inline std::string key(const Row& r){
    if(r.name=="-"||r.section=="-")return {};
    return r.kind+":"+r.section+":"+(r.story?"story:"+std::to_string(r.story):r.name);
}
inline bool valid(const Area& a){
    return token(a.level)&&a.level!="-"&&a.team<=255&&a.live<=65536&&a.dead<=65536&&a.online<=a.live&&a.groups<=65536;
}
inline bool human_appearance(const Row& r){
    const auto& d=r.appearance;
    return r.kind=="npc"&&!r.story&&!r.online&&r.alive&&r.site=="-"&&r.squad=="-"&&
        d.present&&d.extended&&!d.story&&!d.flags&&d.section==r.section&&d.name==r.name&&
        d.model!="-"&&d.profile.present&&!d.display_name.empty()&&csce_detail::valid(d);
}
inline bool valid(const Row& r){
    return (r.native_community>=-1&&r.native_community<=65535&&r.native_task<=2&&
        ((r.native_community==-1&&!r.native_task)||r.kind=="npc")&&
        (!r.native_task||(r.site!="-"&&r.site!="unknown"&&r.alive))&&
        (!r.appearance.present||r.native_community==-1||r.native_community==r.appearance.profile.community))&&
        (!r.appearance.present||human_appearance(r))&&(r.kind=="npc"||r.kind=="mutant"||r.kind=="squad")&&token(r.section)&&r.section!="-"&&token(r.name)&&r.name!="-"&&
        token(r.level)&&r.level!="-"&&token(r.site)&&token(r.squad)&&r.story<=4294967296ULL&&
        r.graph<65536&&r.team<=255&&r.online<=1&&r.alive<=1&&r.members<=65536&&r.free_movement<=1&&
        (r.kind=="squad"?(r.free_movement==0):(r.members==0))&&
        (!r.free_movement||(r.kind=="mutant"&&!r.story&&!r.online&&r.alive&&r.site=="-"&&r.squad=="-"));
}
struct Census {
    uint64_t guid0=0,guid1=0;
    unsigned vertices=0,total=0;
    std::string scope;
    bool complete=false,areas_complete=false;
    std::vector<Area> areas;
    std::vector<Row> rows;
};
inline bool valid(const Census& c){
    if(!token(c.scope)||c.scope=="-"||!c.vertices||c.vertices>65535||c.total>65536||
        c.areas.size()>area_limit||c.rows.size()>row_limit||c.rows.size()>c.total||
        (c.complete&&c.rows.size()!=c.total))return false;
    std::set<std::pair<std::string,unsigned>> areas;
    uint64_t count=0;
    for(const auto& a:c.areas){
        if(!valid(a)||!areas.emplace(a.level,a.team).second)return false;
        count+=uint64_t(a.live)+a.dead+a.groups;
    }
    if(count>c.total||(c.areas_complete&&count!=c.total))return false;
    // Duplicate identities remain visible; consumers refuse ambiguous matches.
    for(const auto& r:c.rows)if(!valid(r)||r.graph>=c.vertices)return false;
    return true;
}
inline void write(std::ostream& out,const Census& c){
    out<<c.scope<<' '<<c.guid0<<' '<<c.guid1<<' '<<c.vertices<<' '<<c.total<<' '<<c.complete<<' '<<c.areas_complete<<' '<<c.areas.size();
    for(const auto& a:c.areas)out<<" A "<<a.level<<' '<<a.team<<' '<<a.live<<' '<<a.online<<' '<<a.dead<<' '<<a.groups;
    out<<' '<<c.rows.size();
    for(const auto& r:c.rows){
        const bool faction=r.native_community>=0||r.native_task;
        out<<(faction?(r.appearance.present?" R4 ":" R3 "):(r.appearance.present?" R2 ":" R "))<<r.kind<<' '<<r.section<<' '<<r.name<<' '<<r.level<<' '<<r.site<<' '<<r.squad<<' '<<r.story<<' '<<r.graph<<' '<<r.team<<' '<<r.online<<' '<<r.alive<<' '<<r.members<<' '<<r.free_movement;
        if(r.appearance.present){
            const auto& d=r.appearance;const auto& p=d.profile;
            out<<' '<<d.model<<' '<<d.squad<<' '<<d.subgroup<<' '<<csce_detail::display_name_hex(d.display_name)
               <<' '<<p.template_id<<' '<<p.specific_id<<' '<<csce_detail::display_name_hex(p.icon)<<' '<<csce_detail::display_name_hex(p.voice)
               <<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;
        }
        if(faction)out<<' '<<r.native_community<<' '<<r.native_task;
    }
}
inline bool read(std::istream& in,Census& output){
    Census c;unsigned complete,areas_complete,n;
    if(!(in>>c.scope>>c.guid0>>c.guid1>>c.vertices>>c.total>>complete>>areas_complete>>n)||complete>1||areas_complete>1||n>area_limit)return false;
    c.complete=complete!=0;c.areas_complete=areas_complete!=0;
    for(unsigned i=0;i<n;++i){Area a;std::string tag;
        if(!(in>>tag>>a.level>>a.team>>a.live>>a.online>>a.dead>>a.groups)||tag!="A")return false;
        c.areas.push_back(std::move(a));}
    if(!(in>>n)||n>row_limit)return false;
    for(unsigned i=0;i<n;++i){Row r;std::string tag;
        if(!(in>>tag>>r.kind>>r.section>>r.name>>r.level>>r.site>>r.squad>>r.story>>r.graph>>r.team>>r.online>>r.alive>>r.members>>r.free_movement)||(tag!="R"&&tag!="R2"&&tag!="R3"&&tag!="R4"))return false;
        if(tag=="R2"||tag=="R4"){
            auto& d=r.appearance;auto& p=d.profile;
            std::string name,icon,voice;
            d.present=d.extended=p.present=true;d.section=r.section;d.name=r.name;
            if(!(in>>d.model>>d.squad>>d.subgroup>>name>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                !csce_detail::display_name_decode(name,d.display_name)||
                !csce_detail::display_name_decode(icon,p.icon)||
                !csce_detail::display_name_decode(voice,p.voice)||!human_appearance(r))return false;
        }
        if(tag=="R3"||tag=="R4"){
            if(!(in>>r.native_community>>r.native_task)||
                (r.native_community==-1&&!r.native_task))return false;
        }
        if(!valid(r))return false;
        c.rows.push_back(std::move(r));}
    if(!end(in)||!valid(c))return false;
    output=std::move(c);return true;
}
inline std::string scan(Census c){
    // Summary and detailed rows are independently bounded. Never claim a
    // complete catalogue after dropping rows.
    while(valid(c)){
        std::ostringstream s;s<<"ZONEPUT ";write(s,c);
        if(s.str().size()<capacity-128)return s.str();
        if(!c.rows.empty()){c.rows.pop_back();c.complete=false;}
        else if(!c.areas.empty()){c.areas.pop_back();c.areas_complete=false;}
        else break;
    }
    return {};
}
struct Snapshot {
    uint64_t revision=0;unsigned owner=0;
    Census census;
};
inline bool parse(const std::string& wire,Snapshot& output){
    if(wire.size()>=capacity)return false;
    std::istringstream in(wire);Snapshot s;std::string op;
    if(!(in>>op>>s.revision>>s.owner)||op!="ZONE")return false;
    if(s.owner){if(!read(in,s.census))return false;}
    else if(!end(in))return false;
    output=std::move(s);return true;
}
struct Store {
    uint64_t revision=0;unsigned owner=0;
    Census census;
    Clock::time_point at{};
    void clear(){if(owner){owner=0;census={};at={};++revision;}}
    std::string submit(unsigned id,unsigned host,const std::string& scope,std::istream& in){
        if(!id||id!=host)return "ERR host_only";
        Census c;if(!read(in,c)||c.scope!=scope)return "ERR invalid_zone";
        // Keep a discontinuity visible to readers even if they missed
        // the interval between expiry and the next successful upload.
        const auto now=Clock::now();
        if(owner&&(owner!=id||census.scope!=c.scope||census.guid0!=c.guid0||
           census.guid1!=c.guid1||census.vertices!=c.vertices||now<at||
           now-at>std::chrono::seconds(5)))clear();
        owner=id;census=std::move(c);at=now;++revision;
        return "OK ZONEPUT";
    }
    std::string view(unsigned host,Clock::time_point now=Clock::now()){
        if(owner&&(owner!=host||now<at||now-at>std::chrono::seconds(5)))clear();
        std::ostringstream s;s<<"ZONE "<<revision<<' '<<owner;
        if(owner){s<<' ';write(s,census);}
        return s.str();
    }
};
inline bool compatible(const Census& a,const Census& b){
    return a.guid0==b.guid0&&a.guid1==b.guid1&&a.vertices==b.vertices;
}
inline bool movable(const Row& local,const Row& remote,const Census& here,const Census& host){
    return valid(local)&&valid(remote)&&compatible(here,host)&&local.free_movement&&remote.free_movement&&
        key(local)==key(remote)&&local.team==remote.team&&local.graph!=remote.graph&&
        local.level!=here.scope&&remote.level!=here.scope&&local.level!=host.scope&&remote.level!=host.scope;
}
inline bool human_movable(const Row& local,const Row& remote,const Census& here,const Census& host){
    return here.complete&&host.complete&&valid(here)&&valid(host)&&compatible(here,host)&&
        valid(local)&&valid(remote)&&human_appearance(local)&&human_appearance(remote)&&
        key(local)==key(remote)&&local.name==remote.name&&local.team==remote.team&&local.team!=255&&
        local.graph!=remote.graph&&local.graph<here.vertices&&remote.graph<host.vertices&&
        local.level!=here.scope&&remote.level!=here.scope&&local.level!=host.scope&&remote.level!=host.scope&&
        csce_detail::equal(local.appearance,remote.appearance);
}
struct Tracker {
    unsigned owner=0;uint64_t revision=0;
    std::string scope;
    std::map<std::string,Row> last;
    void clear(){owner=0;revision=0;scope.clear();last.clear();}
    // Apply only after consecutive host snapshots agree about destination.
    std::set<std::string> confirmed(const Snapshot& snapshot){
        std::set<std::string> result;
        if(!snapshot.owner){clear();return result;}
        if(snapshot.owner==owner&&snapshot.revision<=revision)return result;
        // A gap can contain a server-side clear which the client never read.
        const bool consecutive=snapshot.owner==owner&&snapshot.revision-revision==1&&snapshot.census.scope==scope;
        std::map<std::string,Row> next;
        std::set<std::string> duplicates;
        for(const auto& r:snapshot.census.rows){auto k=key(r);if(k.empty())continue;if(!next.emplace(k,r).second)duplicates.insert(k);}
        for(const auto& k:duplicates)next.erase(k);
        if(consecutive)for(const auto& r:next){
            auto p=last.find(r.first);
            if(p!=last.end()&&r.second.free_movement&&p->second.free_movement&&p->second.graph==r.second.graph&&p->second.level==r.second.level&&p->second.team==r.second.team)result.insert(r.first);
        }
        owner=snapshot.owner;revision=snapshot.revision;scope=snapshot.census.scope;last=std::move(next);return result;
    }
};
}
#endif
