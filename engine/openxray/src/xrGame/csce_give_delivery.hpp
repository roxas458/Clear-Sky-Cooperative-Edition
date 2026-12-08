#pragma once
#include "csce_native_inventory.hpp"
#include <cstring>
#include <vector>
#include <stdexcept>

namespace csce_delivery {
using Id=std::uint64_t;
constexpr unsigned capacity=4096;
constexpr Id max_scope=9007199254740991ULL;

struct Item {
    std::string section,name;
    unsigned bits=0;
    float condition()const{
        float f;static_assert(sizeof(f)==sizeof(bits),"32-bit native condition required");
        std::memcpy(&f,&bits,sizeof(f));return f;
    }
    void condition(float f){std::memcpy(&bits,&f,sizeof(f));}
    bool valid()const{
        return (section=="bread"||section=="bandage"||section=="medkit")&&
            csce_native_inventory::token(name)&&bits<=0x3f800000u;
    }
    bool operator==(const Item& o)const{return section==o.section&&name==o.name&&bits==o.bits;}
};
struct Entry {
    unsigned from=0,to=0,native=65535;
    Item item;
    unsigned stage=0; // 0 awaiting debit, 1 debited, 2 delivered
};
struct Cursor {
    Id scope=0;
    unsigned slot=0,last=0,pending=0,object=65535;
    bool observed=false;
    bool valid()const{
        if(observed&&(!pending||object==65535))return false;
        if(!scope)return !slot&&!last&&!pending&&object==65535;
        return scope<=max_scope&&slot&&slot<=256&&last<=capacity&&object<=65535&&
            (pending?(pending>last&&pending<=capacity):object==65535);
    }
};
// Match asynchronous worker replies to the exact request that produced
// them. Receipt errors from an old actor or work poll are not actionable.
inline bool reply_matches(const std::string& requested,const std::string& answered,
    bool fresh){
    return fresh&&!requested.empty()&&requested==answered;
}
// A destructive action may be issued once per actor incarnation. The
// native registry can still expose the item for several scheduler passes.
struct DebitAttempt {
    Id scope=0,incarnation=0;
    unsigned serial=0,object=65535;
    bool claim(Id s,Id i,unsigned n,unsigned id){
        if(!s||!i||!n||id>=65535)return false;
        if(scope==s&&incarnation==i&&serial==n)return false;
        scope=s;incarnation=i;serial=n;object=id;return true;
    }
};
struct Work {
    unsigned actor=65535,slot=0,serial=0;
    Id incarnation=0,scope=0;
    bool debit=false;
    Entry entry;
    bool recorded=false;
    std::string encode()const{
        std::ostringstream s;
        s<<"NATIVEGIVEWORK 1 "<<actor<<' '<<incarnation<<' '<<scope<<' '<<slot<<' '<<serial<<' '
         <<(debit?"debit":"credit")<<' '<<entry.native<<' '<<entry.item.section<<' '<<entry.item.name<<' '<<entry.item.bits;
        if(recorded)s<<" recorded";
        return s.str();
    }
    static bool decode(const std::string& value,Work& w){
        std::istringstream s(value);std::string op,version,action;Work v;
        using csce_native_inventory::number;
        if(!(s>>op>>version)||op!="NATIVEGIVEWORK"||version!="1"||!number(s,v.actor,65534)||
           !number(s,v.incarnation,max_scope)||!v.incarnation||!number(s,v.scope,max_scope)||!v.scope||
           !number(s,v.slot,256)||!v.slot||!number(s,v.serial,capacity)||!v.serial||
           !(s>>action)||(action!="debit"&&action!="credit")||!number(s,v.entry.native,65534)||
           !(s>>v.entry.item.section>>v.entry.item.name)||!number(s,v.entry.item.bits,0x3f800000u)||
           !v.entry.item.valid())return false;
        if(!(s>>std::ws).eof()){
            std::string flag;
            if(!(s>>flag)||flag!="recorded"||!(s>>std::ws).eof())return false;
            v.recorded=true;
        }
        v.debit=action=="debit";w=std::move(v);return true;
    }
};
inline std::string marker(Id scope,unsigned serial){
    return "cst_give_"+std::to_string(scope)+"_"+std::to_string(serial);
}

// Records are retained for replay from an earlier native save. Serial numbers
// are one-based indices. A participant may have at most one unfinished trade.
template<class Disk> class Journal {
    Disk* disk_=nullptr;
    std::string campaign_;
    Id scope_=0;
    std::vector<Entry> rows_;
    bool store(const std::vector<Entry>& rows){
        std::ostringstream s;s<<"NATIVEGIVE1 "<<campaign_<<' '<<scope_<<' '<<rows.size()<<'\n';
        for(const auto& r:rows)s<<r.from<<' '<<r.to<<' '<<r.native<<' '<<r.item.section<<' '
            <<r.item.name<<' '<<r.item.bits<<' '<<r.stage<<'\n';
        if(!disk_->save("native_give.cst",s.str()))return false;
        rows_=rows;return true;
    }
    static bool involved(const Entry& r,unsigned slot){return r.from==slot||r.to==slot;}
public:
    Id scope()const{return scope_;}
    unsigned count()const{return static_cast<unsigned>(rows_.size());}
    bool delivered(unsigned id)const{return id&&id<=rows_.size()&&rows_[id-1].stage==2;}
    unsigned stage(unsigned id)const{return id&&id<=rows_.size()?rows_[id-1].stage:0;}
    void attach(Disk& disk,const std::string& campaign,Id seed){
        if(!disk.enabled||!csce_native_inventory::token(campaign)||disk_)throw std::runtime_error("Invalid native transfer store");
        std::string bytes;
        if(disk.load("native_give.cst",bytes)){
            using csce_native_inventory::number;
            std::istringstream s(bytes);std::string tag,key;unsigned count;
            if(!(s>>tag>>key)||tag!="NATIVEGIVE1"||key!=campaign||!number(s,scope_,max_scope)||!scope_||
               !number(s,count,capacity))throw std::runtime_error("Invalid native transfer header");
            bool busy[257]{};
            for(unsigned i=0;i<count;++i){
                Entry r;
                if(!number(s,r.from,256)||!number(s,r.to,256)||!r.from||!r.to||r.from==r.to||
                   !number(s,r.native,65534)||!(s>>r.item.section>>r.item.name)||
                   !number(s,r.item.bits,0x3f800000u)||!number(s,r.stage,2)||!r.item.valid())
                    throw std::runtime_error("Invalid native transfer record");
                if(busy[r.from]||busy[r.to])throw std::runtime_error("Overlapping native transfers");
                if(r.stage<2)busy[r.from]=busy[r.to]=true;
                rows_.push_back(r);
            }
            if(!(s>>std::ws).eof())throw std::runtime_error("Trailing native transfer data");
        }else{
            if(!seed||seed>max_scope)throw std::runtime_error("Invalid native transfer identity");
            scope_=seed;
        }
        campaign_=campaign;disk_=&disk;
        if(bytes.empty()&&!store({}))throw std::runtime_error("Cannot initialize native transfer store");
    }
    bool ready()const{return disk_&&disk_->enabled&&!disk_->fault;}
    std::string begin(unsigned from,unsigned to,unsigned native,const Item& item){
        if(!ready())return "ERR native_give_persistence";
        if(!from||!to||from>256||to>256||from==to||native>=65535||!item.valid())return "ERR native_give_item";
        if(rows_.size()>=capacity)return "ERR native_give_capacity";
        for(const auto& row:rows_)if(row.stage<2&&(involved(row,from)||involved(row,to)))return "ERR native_give_busy";
        auto next=rows_;next.push_back({from,to,native,item,0});
        return store(next)?"OK":"ERR native_give_persistence";
    }
    std::string work(unsigned slot,unsigned actor,Id incarnation,Id scope,unsigned last){
        if(!ready()||!slot||slot>256||actor>=65535||!incarnation||incarnation>max_scope||
           (scope&&scope!=scope_)||(!scope&&last)||last>rows_.size())return "ERR native_give_cursor";
        if(last&&!involved(rows_[last-1],slot))return "ERR native_give_cursor";
        for(unsigned i=0;i<rows_.size();++i){
            const auto& r=rows_[i];
            if(!involved(r,slot))continue;
            const bool debit=r.from==slot;
            // A saved cursor is a replay hint. It cannot acknowledge an
            // unfinished transfer or release the recipient by polling.
            if(i<last&&r.stage>=(debit?1u:2u))continue;
            if(!debit&&!r.stage)return "NATIVEGIVEWAIT";
            return Work{actor,slot,i+1,incarnation,scope_,debit,r,r.stage>=(debit?1u:2u)}.encode();
        }
        return "NATIVEGIVEIDLE";
    }
    std::string acknowledge(unsigned slot,Id scope,unsigned serial,unsigned object,
        const std::string& name,const csce_native_inventory::Snapshot& snapshot){
        if(!ready()||scope!=scope_||!serial||serial>rows_.size()||object>=65535||
           !snapshot.complete||!snapshot.equipment_observed||!csce_native_inventory::valid(snapshot))
            return "ERR native_give_receipt";
        const auto& r=rows_[serial-1];
        const bool debit=r.from==slot;
        if(!debit&&r.to!=slot)return "ERR native_give_identity";
        const auto found=snapshot.items.find(object);
        if(debit){
            if(object!=r.native||name!=r.item.name||found!=snapshot.items.end())
                return "ERR native_give_debit_evidence";
        }else{
            if(!r.stage)return "ERR native_give_order";
            if(name!=marker(scope,serial)||found==snapshot.items.end()||
               found->second.section!=r.item.section||
               found->second.condition!=unsigned(r.item.condition()*1000.f+.5f))
                return "ERR native_give_credit_evidence";
        }
        const unsigned stage=debit?1u:2u;
        if(r.stage<stage){
            auto next=rows_;next[serial-1].stage=stage;
            if(!store(next))return "ERR native_give_persistence";
        }
        return "OK NATIVEGIVERECEIPT";
    }

};
}
