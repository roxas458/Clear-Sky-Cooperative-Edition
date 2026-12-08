#pragma once
#include "csce_dynamic_world.hpp"
#include <limits>
namespace csce_objects {
using Clock=csce_dynamic::Clock;
using Row=csce_dynamic::Row;
inline bool eligible(const Row& r){
    return csce_dynamic::valid(r)&&csce_dynamic::moving(r)&&!r.story&&
        r.name!="-"&&r.section!="-";
}
inline bool same(const Row& a,const Row& b){
    return a.id==b.id&&csce_dynamic::key(a)==csce_dynamic::key(b)&&
        csce_dynamic::distance2(a,b)<=1.f;
}
struct Lease {
    uint64_t serial=0;
    unsigned player=0;
    Row row;
    Clock::time_point expires{};
};
// Under the world mutex. A lease is a reservation, NOT permission to
// spawn an inventory item. No native mutation or claim-completion path.
class Reservations {
    unsigned owner=0;
    std::string map;
    uint64_t revision=0,next=0,high_water=0;
    Clock::time_point sampled{};
    std::map<unsigned,Row> previous,confirmed;
    std::map<unsigned,Lease> leases;
public:
    void clear(){
        owner=0;map.clear();revision=0;sampled={};
        previous.clear();confirmed.clear();leases.clear();
        // Keep serial monotonic across scope resets.
    }
    void expire(Clock::time_point now){
        if(owner&&(now<sampled||now-sampled>std::chrono::seconds(4))){clear();return;}
        for(auto it=leases.begin();it!=leases.end();){
            if(now>=it->second.expires)it=leases.erase(it);else ++it;
        }
    }
    void observe(unsigned host,uint64_t rev,const csce_dynamic::World& w,Clock::time_point now){
        expire(now);
        // Replayed or delayed observations cannot recreate a reservation
        // baseline. The dynamic store revision is monotonic for this server.
        if(!rev||rev<=high_water)return;
        high_water=rev;
        if(!host||!w.complete||w.map=="-"||!csce_dynamic::valid(w)){clear();return;}
        if(owner!=host||map!=w.map||(revision&&rev!=revision+1))clear();
        csce_dynamic::Index index(w);
        std::map<unsigned,Row> rows;
        std::map<std::string,unsigned> names;
        for(const auto& row:w.rows)++names[row.name];
        for(const auto& item:index.unique)if(eligible(*item.second)&&names[item.second->name]==1)
            rows.emplace(item.second->id,*item.second);
        confirmed.clear();
        for(const auto& item:rows){
            const auto prior=previous.find(item.first);
            if(prior!=previous.end()&&same(prior->second,item.second))confirmed.emplace(item);
        }
        for(auto it=leases.begin();it!=leases.end();){
            const auto found=confirmed.find(it->first);
            if(found==confirmed.end()||!same(it->second.row,found->second))it=leases.erase(it);
            else ++it;
        }
        previous=std::move(rows);owner=host;map=w.map;revision=rev;sampled=now;
    }
    std::string info(unsigned host,const std::string& scope,Clock::time_point now){
        expire(now);
        if(!owner||owner!=host||map!=scope)return "ERR object_unavailable";
        return "OBJECTINFO 1 "+std::to_string(revision)+" "+map+" "+
            std::to_string(confirmed.size())+" "+std::to_string(leases.size());
    }
    std::string reserve(unsigned player,unsigned host,const std::string& scope,
        uint64_t rev,unsigned id,float x,float y,float z,bool ready,Clock::time_point now){
        expire(now);
        if(!owner||owner!=host||map!=scope)return "ERR object_unavailable";
        if(rev!=revision)return "ERR object_revision";
        if(!player||!ready||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))
            return "ERR object_not_nearby";
        const auto row=confirmed.find(id);
        if(row==confirmed.end())return "ERR object_uncertain";
        const auto& r=row->second;
        const float dx=x-r.x,dy=y-r.y,dz=z-r.z;
        if(dx*dx+dy*dy+dz*dz>9.f)return "ERR object_not_nearby";
        const auto existing=leases.find(id);
        if(existing!=leases.end())return "ERR object_reserved";
        for(const auto& item:leases)if(item.second.player==player)return "ERR object_pending";
        if(next==(std::numeric_limits<uint64_t>::max)())return "ERR object_serial_limit";
        Lease l{++next,player,r,now+std::chrono::seconds(5)};
        leases.emplace(id,l);
        return "OBJECTLEASE 1 "+std::to_string(l.serial)+" "+std::to_string(id)+" "+r.section;
    }
    std::string cancel(unsigned player,uint64_t serial,Clock::time_point now){
        expire(now);
        for(auto it=leases.begin();it!=leases.end();++it)if(it->second.serial==serial){
            if(it->second.player!=player)return "ERR object_lease";
            leases.erase(it);return "OK OBJECTCANCEL";
        }
        return "ERR object_lease";
    }
    void leave(unsigned player){
        for(auto it=leases.begin();it!=leases.end();){
            if(it->second.player==player)it=leases.erase(it);else ++it;
        }
    }
};
}
