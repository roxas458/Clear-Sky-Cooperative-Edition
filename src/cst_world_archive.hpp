#pragma once
#include "cst_persistent_world.hpp"
#include "cst_campaign_catalog.hpp"
#include "cst_zone_census.hpp"
#include "cst_dynamic_world.hpp"
namespace cst_world_archive {
using Clock=cst_zone::Clock;
constexpr size_t limit=cst_zone::capacity+cst_dynamic::capacity+1024;
struct Record {
    std::string campaign,owner;
    uint64_t revision=0,size=0,sum=0;
    cst_zone::Census zone;
    cst_dynamic::World dynamic;
};
inline bool valid(const Record& r){
    return cst_catalog::campaign_ok(r.campaign)&&cst_catalog::name_ok(r.owner)&&
        r.revision&&r.size>12&&r.size<=cst_checkpoint::limit&&
        cst_zone::valid(r.zone)&&cst_dynamic::valid(r.dynamic)&&r.zone.scope==r.dynamic.map;
}
inline std::string encode(const Record& r){
    if(!valid(r))return {};
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)
        <<"WORLDARCHIVE1 "<<r.campaign<<' '<<r.owner<<' '<<r.revision<<' '<<r.size<<' '<<r.sum<<'\n';
    cst_zone::write(s,r.zone);s<<'\n';cst_dynamic::write(s,r.dynamic);
    auto bytes=s.str();return bytes.size()<limit?bytes:std::string{};
}
inline bool decode(const std::string& bytes,Record& result){
    if(bytes.empty()||bytes.size()>=limit)return false;
    const auto a=bytes.find('\n');
    if(a==std::string::npos||a>256)return false;
    const auto b=bytes.find('\n',a+1);
    if(b==std::string::npos||bytes.find('\n',b+1)!=std::string::npos)return false;
    Record r;std::string tag,extra;
    std::istringstream meta(bytes.substr(0,a)),zone(bytes.substr(a+1,b-a-1)),dynamic(bytes.substr(b+1));
    meta.imbue(std::locale::classic());zone.imbue(std::locale::classic());dynamic.imbue(std::locale::classic());
    if(!(meta>>tag>>r.campaign>>r.owner>>r.revision>>r.size>>r.sum)||tag!="WORLDARCHIVE1"||
       (meta>>extra)||!cst_zone::read(zone,r.zone)||!cst_dynamic::read(dynamic,r.dynamic)||
       !cst_dynamic::end(dynamic)||!valid(r))return false;
    result=std::move(r);return true;
}
template<class Store> bool fresh(const Store& s,unsigned host,Clock::time_point now){
    return host&&s.owner==host&&now>=s.at&&now-s.at<=std::chrono::seconds(3);
}
struct Counts {unsigned npc=0,mutant=0,squad=0,objects=0;};
inline Counts counts(const Record& r){
    Counts c;
    for(const auto& row:r.zone.rows){
        if(row.kind=="npc")++c.npc;
        else if(row.kind=="mutant")++c.mutant;
        else if(row.kind=="squad")++c.squad;
    }
    c.objects=static_cast<unsigned>(r.dynamic.rows.size());return c;
}
template<class Disk> class Archive {
    Disk* disk=nullptr;
    Record saved;
    std::string campaign,owner;
    bool bound(uint64_t revision,const std::string& bytes)const{
        return saved.revision&&saved.revision==revision&&saved.size==bytes.size()&&
            saved.sum==cst_persist::checksum(bytes);
    }
public:
    void attach(Disk& d,const std::string& key,const std::string& host){
        if(disk||!cst_catalog::campaign_ok(key)||!cst_catalog::name_ok(host))
            throw std::runtime_error("Invalid world archive configuration");
        std::string payload;Record candidate;
        if(d.load("world_archive.cst",payload)&&
           (!decode(payload,candidate)||candidate.campaign!=key||candidate.owner!=host))
            throw std::runtime_error("Invalid world archive; preserve files for recovery");
        saved=std::move(candidate);campaign=key;owner=host;disk=&d;
    }
    std::string status(uint64_t checkpoint,const std::string& bytes)const{
        if(!disk)return "ERR no_campaign";
        if(!saved.revision)return "WORLDARCHIVE 1 EMPTY";
        const auto c=counts(saved);
        return "WORLDARCHIVE 1 "+std::string(bound(checkpoint,bytes)?"BOUND":"STALE")+" "+
            std::to_string(saved.revision)+" "+saved.zone.scope+" "+
            std::to_string(c.npc)+" "+std::to_string(c.mutant)+" "+std::to_string(c.squad)+" "+
            std::to_string(c.objects)+" "+std::to_string(saved.zone.complete)+" "+
            std::to_string(saved.dynamic.complete);
    }
    template<class Zone,class Dynamic>
    std::string capture(unsigned id,unsigned host,uint64_t requested,uint64_t checkpoint,
        const std::string& bytes,const std::string& map,const Zone& z,const Dynamic& d,Clock::time_point now){
        if(!disk)return "ERR no_campaign";
        if(!host||id!=host)return "ERR host_only";
        if(disk->fault)return "ERR persistence_failed";
        if(!requested||requested!=checkpoint||!cst_checkpoint::header_ok(bytes))return "ERR stale_checkpoint";
        if(saved.revision>=checkpoint)return "ERR archive_already_saved";
        if(!fresh(z,host,now)||!fresh(d,host,now)||z.census.scope!=map||d.current.map!=map||
           (z.at>d.at?z.at-d.at:d.at-z.at)>std::chrono::seconds(2))return "ERR archive_wait_world";
        Record candidate{campaign,owner,checkpoint,static_cast<uint64_t>(bytes.size()),
            cst_persist::checksum(bytes),z.census,d.current};
        const auto payload=encode(candidate);
        if(payload.empty())return "ERR archive_invalid";
        if(!disk->save("world_archive.cst",payload))return "ERR persistence_failed";
        saved=std::move(candidate);return "OK WORLDARCHIVE "+std::to_string(checkpoint);
    }
    template<class Zone,class Dynamic>
    std::string compare(uint64_t checkpoint,const std::string& bytes,unsigned host,
        const Zone& z,const Dynamic& d,Clock::time_point now)const{
        if(!disk)return "ERR no_campaign";
        if(!bound(checkpoint,bytes))return "ERR stale_checkpoint";
        if(!fresh(z,host,now)||!fresh(d,host,now)||z.census.scope!=saved.zone.scope||
           d.current.map!=saved.dynamic.map||!cst_zone::compatible(z.census,saved.zone))
            return "ERR archive_wait_world";
        std::map<std::string,const cst_zone::Row*> a,b;
        std::set<std::string> duplicate;
        std::map<std::string,unsigned> saved_names,current_names;
        std::map<std::string,std::string> saved_identity,current_identity;
        for(const auto& r:saved.zone.rows){
            ++saved_names[r.name];saved_identity.emplace(r.name,cst_zone::key(r));
            if(!a.emplace(cst_zone::key(r),&r).second)duplicate.insert(cst_zone::key(r));
        }
        for(const auto& r:z.census.rows){
            ++current_names[r.name];current_identity.emplace(r.name,cst_zone::key(r));
            if(!b.emplace(cst_zone::key(r),&r).second)duplicate.insert(cst_zone::key(r));
        }
        for(const auto& item:a){
            const auto& name=item.second->name;
            if(name=="unknown"||saved_names[name]>1||current_names[name]>1||
               (current_identity.count(name)&&current_identity.at(name)!=item.first))duplicate.insert(item.first);
        }
        for(const auto& item:b){
            const auto& name=item.second->name;
            if(name=="unknown"||saved_names[name]>1||current_names[name]>1||
               (saved_identity.count(name)&&saved_identity.at(name)!=item.first))duplicate.insert(item.first);
        }
        unsigned matched=0,changed=0;
        for(const auto& item:a){
            const auto it=b.find(item.first);
            if(it==b.end()||duplicate.count(item.first))continue;
            ++matched;const auto& x=*item.second;const auto& y=*it->second;
            if(x.name!=y.name||x.level!=y.level||x.graph!=y.graph||x.team!=y.team||x.alive!=y.alive||
               (x.native_community>=0&&y.native_community>=0&&x.native_community!=y.native_community)||
               (x.native_task&&y.native_task&&x.native_task!=y.native_task)||
               x.online!=y.online||x.members!=y.members||x.site!=y.site||x.squad!=y.squad)++changed;
        }
        const auto objects=cst_dynamic::compare(d.current,saved.dynamic);
        return "WORLDCOMPARE 1 "+std::to_string(saved.revision)+" "+std::to_string(matched)+" "+
            std::to_string(changed)+" "+std::to_string(duplicate.size())+" "+
            std::to_string(objects.matched)+" "+std::to_string(objects.different)+" "+
            std::to_string(objects.ambiguous)+" "+
            std::to_string(saved.zone.complete&&z.census.complete&&objects.complete&&duplicate.empty());
    }
};
}
