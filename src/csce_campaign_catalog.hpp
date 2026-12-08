#pragma once
// Persistent campaign identity is distinct from a temporary transport ID.
// Names are NOT authenticated accounts. No native save or actor mutation.
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
namespace csce_catalog {
constexpr unsigned max_online=4, max_registered=256, schema=1;
inline bool name_ok(const std::string& n){
    return !n.empty()&&n.size()<=48&&n.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline std::string canonical(std::string n){
    for(char& c:n)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
    return n;
}
inline bool campaign_ok(const std::string& n){
    return name_ok(n)&&n.size()<=32&&n==canonical(n)&&n.front()!='-'&&n.front()!='_';
}
inline bool slot_count(const std::string& n,unsigned& out){
    if(n.size()!=1||n[0]<'1'||n[0]>'4')return false;
    out=static_cast<unsigned>(n[0]-'0');return true;
}
struct Record {
    std::string campaign,owner;
    unsigned slots=max_online,next=1;
    std::map<std::string,unsigned> players;
};
inline std::string encode(const Record& r){
    std::ostringstream s;
    s<<"CAMPAIGN1 "<<r.campaign<<' '<<r.owner<<' '<<r.slots<<' '<<r.next<<' '<<r.players.size();
    for(const auto& row:r.players)s<<' '<<row.first<<' '<<row.second;
    return s.str();
}
inline bool decode(const std::string& bytes,Record& result){
    if(bytes.size()>32768)return false;
    std::istringstream in(bytes);Record r;std::string tag,extra;unsigned count;
    if(!(in>>tag>>r.campaign>>r.owner>>r.slots>>r.next>>count)||tag!="CAMPAIGN1"||
       !campaign_ok(r.campaign)||!name_ok(r.owner)||r.slots<1||r.slots>max_online||
       count>max_registered||r.next!=count+1)return false;
    std::set<unsigned> ids;
    for(unsigned i=0;i<count;++i){
        std::string name;unsigned id;
        if(!(in>>name>>id)||!name_ok(name)||name!=canonical(name)||id<1||id>=r.next||
           !ids.insert(id).second||!r.players.emplace(name,id).second)return false;
    }
    if(in>>extra)return false;
    result=std::move(r);return true;
}
enum class Phase { awaiting_host, awaiting_world, host_relay };
inline const char* phase_name(Phase p){
    switch(p){
    case Phase::awaiting_host:return "awaiting_host";
    case Phase::awaiting_world:return "awaiting_world";
    case Phase::host_relay:return "host_relay";
    }
    return "awaiting_host";
}
inline Phase phase(unsigned host,bool loaded){
    return !host?Phase::awaiting_host:loaded?Phase::host_relay:Phase::awaiting_world;
}
// Disk provides locked, checksummed, atomic load/save. This template keeps
// the catalog independent of the networking/engine and allows fake-disk tests.
template<class Disk> class Campaign {
    Disk* disk=nullptr;
    Record record;
    std::map<unsigned,unsigned> online; // transport ID -> persistent slot
public:
    bool enabled()const{return disk!=nullptr;}
    const Record& meta()const{return record;}
    void attach(Disk& d,const std::string& key,const std::string& owner,unsigned slots){
        if(enabled()||!campaign_ok(key)||!name_ok(owner)||!slots||slots>max_online)
            throw std::runtime_error("Invalid campaign configuration");
        Record candidate;candidate.campaign=key;candidate.owner=owner;candidate.slots=slots;
        std::string data;
        if(d.load("campaign.cst",data)){
            if(!decode(data,candidate)||candidate.campaign!=key||candidate.owner!=owner||candidate.slots!=slots)
                throw std::runtime_error("Campaign metadata mismatch or corruption");
        }else if(!d.save("campaign.cst",encode(candidate)))
            throw std::runtime_error("Cannot initialize campaign");
        record=std::move(candidate);online.clear();disk=&d;
    }
    std::string join(unsigned connection,const std::string& name){
        if(!enabled())return {};
        if(disk->fault)return "ERR persistence_failed";
        if(!connection||!name_ok(name)||online.count(connection))return "ERR campaign_identity";
        if(online.size()>=record.slots)return "ERR campaign_full";
        const auto key=canonical(name);
        if(key==canonical(record.owner)&&name!=record.owner)return "ERR campaign_owner_case";
        auto found=record.players.find(key);
        if(found!=record.players.end())
            for(const auto& row:online)if(row.second==found->second)return "ERR campaign_name_in_use";
        // Duplicate names are rejected first. Reserve the absent owner's
        // place without registering a new participant or writing to disk.
        if(name!=record.owner&&online.size()+1>=record.slots){
            const auto owner=record.players.find(canonical(record.owner));
            bool owner_online=false;
            if(owner!=record.players.end())
                for(const auto& row:online)if(row.second==owner->second)owner_online=true;
            if(!owner_online)return "ERR campaign_host_reserved";
        }
        if(found!=record.players.end()){
            online.emplace(connection,found->second);return {};
        }
        if(record.players.size()>=max_registered)return "ERR campaign_roster_full";
        Record candidate=record;
        const auto slot=candidate.next++;
        candidate.players.emplace(key,slot);
        // Durable registration before exposing the new participant.
        if(!disk->save("campaign.cst",encode(candidate)))return "ERR persistence_failed";
        record=std::move(candidate);online.emplace(connection,slot);return {};
    }
    void leave(unsigned connection){online.erase(connection);}
    unsigned player(unsigned connection)const{
        auto i=online.find(connection);return i==online.end()?0:i->second;
    }
    std::string info(unsigned host,bool loaded,uint64_t checkpoint)const{
        if(!enabled())return "ERR no_campaign";
        return std::string("CAMPAIGNINFO 1 ")+record.campaign+" "+record.owner+" "+
            phase_name(phase(host,loaded))+" "+std::to_string(online.size())+" "+
            std::to_string(record.slots)+" "+std::to_string(record.players.size())+" "+
            std::to_string(checkpoint)+" "+(disk->fault?"fault":"ok");
    }
    std::string roster()const{
        if(!enabled())return "ERR no_campaign";
        std::ostringstream s;s<<"CAMPAIGNROSTER 1 "<<online.size();
        for(const auto& row:online)s<<' '<<row.first<<':'<<row.second;
        return s.str();
    }
};
}
