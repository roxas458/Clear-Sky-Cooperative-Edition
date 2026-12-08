#pragma once
// Experimental native shared stash. A ticket is consumed exactly once on
// this server session; a failed/ambiguous native operation freezes the stash.
// This is NOT a durable transaction across independent game save rollbacks.
#include <chrono>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
namespace csce_stash {
using Clock=std::chrono::steady_clock;
using Id=uint64_t;
inline bool allowed(const std::string& section){
    return section=="bread"||section=="bandage"||section=="medkit";
}
inline bool end(std::istream& in){in>>std::ws;return in.eof();}
inline bool read_id(std::istream& in,Id& id){
    std::string word;
    if(!(in>>word)||word.empty()||word.size()>20||
       word.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{id=std::stoull(word);return id!=0;}catch(...){return false;}
}
constexpr unsigned capacity=64;
struct Item {Id serial=0;std::string section;};
struct Ticket {
    Id id=0;unsigned player=0;bool deposit=false;
    Item item;Clock::time_point expires{};
};
struct Ledger {
    Id next=static_cast<Id>(std::chrono::system_clock::now().time_since_epoch().count()/1000);
    uint64_t revision=1;
    std::map<Id,Item> items;
    std::map<unsigned,Ticket> pending;
    // Uncertain grants are never returned automatically.
    std::map<Id,Ticket> uncertain;
    bool touched=false,frozen=false;
    std::string reason="-";
    void freeze(const char* why){
        if(!touched||frozen)return;
        frozen=true;reason=why;
        for(const auto& row:pending)uncertain.emplace(row.second.id,row.second);
        pending.clear();++revision;
    }
    void scope_changed(){freeze("scope_changed");}
    void leave(unsigned){freeze("participant_left");}
    void sweep(Clock::time_point now=Clock::now()){
        for(const auto& row:pending)if(now>=row.second.expires){
            freeze("ticket_expired");return;
        }
    }
    std::string view(unsigned player){
        sweep();
        std::ostringstream s;
        s<<"NSTASH "<<revision<<' '<<(frozen?"FROZEN":"OPEN")<<' '<<reason
         <<" items="<<items.size()<<" uncertain="<<uncertain.size();
        for(const auto& row:items)s<<" | I "<<row.first<<' '<<row.second.section;
        const auto i=pending.find(player);
        if(i!=pending.end())s<<" | P "<<i->second.id<<' '<<(i->second.deposit?"put":"take")<<' '<<i->second.item.section;
        return s.str();
    }
    std::string begin(unsigned player,bool ready,bool deposit,std::istream& in){
        sweep();
        if(frozen)return "ERR stash_frozen";
        if(!player||!ready)return "ERR stash_not_near_host";
        if(pending.count(player))return "ERR stash_pending";
        Item item;
        if(deposit){
            if(!(in>>item.section)||!allowed(item.section)||!end(in))return "ERR invalid_stash_item";
            unsigned reserved=0;
            for(const auto& row:pending)if(row.second.deposit)++reserved;
            if(items.size()+reserved>=capacity)return "ERR stash_full";
        }else{
            if(!read_id(in,item.serial)||!end(in))return "ERR invalid_stash_serial";
            auto row=items.find(item.serial);
            if(row==items.end())return "ERR stash_missing";
            item=row->second;
        }
        // Never wrap a ticket into a reusable value.
        if(next==UINT64_MAX)return "ERR stash_ticket_limit";
        const Id id=++next;
        if(deposit)item.serial=id;
        Ticket t{id,player,deposit,item,Clock::now()+std::chrono::seconds(20)};
        pending.emplace(player,t);
        // A withdrawal is debited BEFORE authorizing the native spawn.
        if(!deposit)items.erase(item.serial);
        touched=true;++revision;
        return "NINVTX "+std::to_string(id)+" "+(deposit?"put":"take")+" "+
            std::to_string(item.serial)+" "+item.section;
    }
    std::string finish(unsigned player,bool ok,std::istream& in){
        sweep();Id id=0;
        if(!read_id(in,id)||!end(in))return "ERR invalid_stash_ticket";
        if(frozen)return "ERR stash_frozen";
        auto row=pending.find(player);
        if(row==pending.end()||row->second.id!=id)return "ERR stash_ticket";
        if(!ok){freeze("native_uncertain");return "ERR stash_frozen";}
        if(row->second.deposit){
            if(!items.emplace(row->second.item.serial,row->second.item).second){
                freeze("serial_conflict");return "ERR stash_frozen";
            }
        }
        pending.erase(row);++revision;
        return "NINVOK "+std::to_string(id);
    }
};
}
