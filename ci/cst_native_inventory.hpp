#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <sstream>
#include <chrono>
#include <utility>
namespace cst_native_inventory {
using Clock=std::chrono::steady_clock;
constexpr unsigned limit=64;
struct Item {
    std::string section;
    unsigned condition=0,place=0,slot=0;
    bool operator==(const Item& o)const{
        return section==o.section&&condition==o.condition&&place==o.place&&slot==o.slot;
    }
};
inline bool token(const std::string& s){
    return !s.empty()&&s.size()<=80&&s!="-"&&s.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool valid(const Item& i){
    return token(i.section)&&i.condition<=1000&&i.place<=65535&&i.slot<=65535;
}
struct Snapshot {
    unsigned native=65535;
    uint64_t incarnation=0;
    std::string map;
    unsigned total=0;
    bool complete=false;
    std::map<unsigned,Item> items;
    bool equipment_observed=false;
    unsigned active=65535,outfit=65535;
};
inline bool valid(const Snapshot& s){
    if(s.native>=65535||!s.incarnation||s.incarnation>9007199254740991ULL||
       !token(s.map)||s.total>65535||s.items.size()>limit||s.items.size()>s.total||
       (s.complete&&s.items.size()!=s.total))return false;
    for(const auto& row:s.items)if(row.first>=65535||row.first==s.native||!valid(row.second))return false;
    if(!s.equipment_observed)return s.active==65535&&s.outfit==65535;
    return (s.active==65535||s.items.count(s.active))&&
        (s.outfit==65535||s.items.count(s.outfit));
}
inline void write(std::ostream& out,const Snapshot& s){
    out<<s.native<<' '<<s.incarnation<<' '<<s.map<<' '<<s.total<<' '<<s.complete<<' '<<s.items.size();
    for(const auto& row:s.items)out<<' '<<row.first<<' '<<row.second.section<<' '<<row.second.condition
        <<' '<<row.second.place<<' '<<row.second.slot;
    if(s.equipment_observed)out<<" E "<<s.active<<' '<<s.outfit;
}
inline bool read(std::istream& in,Snapshot& output){
    Snapshot s;unsigned complete,n;
    if(!(in>>s.native>>s.incarnation>>s.map>>s.total>>complete>>n)||complete>1||n>limit)return false;
    s.complete=complete!=0;
    for(unsigned i=0;i<n;++i){
        unsigned id;Item item;
        if(!(in>>id>>item.section>>item.condition>>item.place>>item.slot)||
            !s.items.emplace(id,std::move(item)).second)return false;
    }
    in>>std::ws;
    if(!in.eof()){
        std::string tag;
        if(!(in>>tag>>s.active>>s.outfit)||tag!="E")return false;
        s.equipment_observed=true;
        in>>std::ws;
    }
    if(!in.eof()||!valid(s))return false;
    output=std::move(s);return true;
}
struct Record {
    uint64_t binding=0,revision=0;
    Snapshot snapshot;
    Clock::time_point at{};
};
// All keys belong to a single connection and current actor incarnation.
// These observations never grant ownership or cause native item creation.
class Store {
    std::map<unsigned,Record> rows_;
    uint64_t next_=1;
public:
    void remove(unsigned connection){rows_.erase(connection);}
    bool put(unsigned connection,uint64_t binding,const Snapshot& s,Clock::time_point now){
        if(!connection||!binding||!valid(s)||(!rows_.count(connection)&&rows_.size()>=4))return false;
        auto& row=rows_[connection];
        if(row.binding==binding&&now<row.at)return false;
        const auto& old=row.snapshot;
        if(row.binding==binding&&old.native==s.native&&old.incarnation==s.incarnation&&old.map==s.map&&
           old.total==s.total&&old.complete==s.complete&&old.items==s.items&&
           old.equipment_observed==s.equipment_observed&&old.active==s.active&&old.outfit==s.outfit){
            row.at=now;return true;
        }
        row={binding,next_++,s,now};return true;
    }
    const Record* current(unsigned connection,uint64_t binding,Clock::time_point now)const{
        auto it=rows_.find(connection);
        if(it==rows_.end()||!binding||it->second.binding!=binding||now<it->second.at||
           now-it->second.at>std::chrono::seconds(4))return nullptr;
        return &it->second;
    }
    std::string view(unsigned connection,uint64_t binding,Clock::time_point now)const{
        const auto* row=current(connection,binding,now);
        if(!row)return "ERR native_inventory_unavailable";
        std::ostringstream s;s<<"NATIVEINV 1 "<<connection<<' '<<row->binding<<' '<<row->revision<<' ';
        write(s,row->snapshot);return s.str();
    }
};
}
