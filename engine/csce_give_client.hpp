#pragma once
#include "csce_give_delivery.hpp"
#include <vector>
#include <set>
namespace csce_give_client {
constexpr uint64_t max_identity=9007199254740991ULL;
inline bool end(std::istream& in){in>>std::ws;return in.eof();}
struct Selection {
    unsigned target=0,native=65535,item=65535;
    uint64_t binding=0;
    std::string map;
    csce_native_inventory::Item observation;
    csce_delivery::Item payload;
    uint64_t incarnation=0;
    bool valid()const{
        return target&&binding&&binding<=max_identity&&native<65535&&item<65535&&item!=native&&
            csce_native_inventory::token(map)&&csce_native_inventory::valid(observation);
    }
    bool operator==(const Selection& o)const{
        return target==o.target&&binding==o.binding&&native==o.native&&item==o.item&&
            map==o.map&&observation==o.observation&&payload==o.payload&&incarnation==o.incarnation;
    }
};
inline std::string select(const Selection& s,bool direct=false){
    if(!s.valid())return {};
    std::ostringstream out;
    const bool native=s.incarnation||!s.payload.section.empty()||!s.payload.name.empty()||s.payload.bits;
    if(native&&(!s.payload.valid()||unsigned(s.payload.condition()*1000.f+.5f)!=s.observation.condition||!s.incarnation||s.incarnation>max_identity||s.payload.section!=s.observation.section))return {};
    if(direct&&!native)return {};
    out<<(native?(direct?"NATIVEGIVESELECT3 ":"NATIVEGIVESELECT2 "):"NATIVEGIVESELECT ")<<s.target<<' '<<s.binding<<' '<<s.native<<' '<<s.map<<' '
        <<s.item<<' '<<s.observation.section<<' '<<s.observation.condition<<' '
        <<s.observation.place<<' '<<s.observation.slot;
    if(native)out<<' '<<s.incarnation<<' '<<s.payload.name<<' '<<s.payload.bits;
    return out.str();
}
inline bool read_selection(std::istream& in,Selection& s){
    using csce_native_inventory::number;
    return number(in,s.target,4294967295ULL)&&number(in,s.binding,max_identity)&&
        number(in,s.native,65534)&&(in>>s.map)&&number(in,s.item,65534)&&
        (in>>s.observation.section)&&number(in,s.observation.condition,1000)&&
        number(in,s.observation.place,65535)&&number(in,s.observation.slot,65535)&&s.valid();
}
inline bool read_native_selection(std::istream& in,Selection& s){
    if(!read_selection(in,s)||!csce_native_inventory::number(in,s.incarnation,max_identity)||!s.incarnation||
       !(in>>s.payload.name)||!csce_native_inventory::number(in,s.payload.bits,0x3f800000u))return false;
    s.payload.section=s.observation.section;
    return s.payload.valid()&&unsigned(s.payload.condition()*1000.f+.5f)==s.observation.condition;
}
struct Row {
    unsigned from=0,to=0,item=65535,condition=0;
    uint64_t from_binding=0,to_binding=0,nonce=0,revision=0;
    std::string phase,section;
};
inline bool read_row(std::istream& in,Row& r){
    using csce_native_inventory::number;
    return number(in,r.from,4294967295ULL)&&number(in,r.from_binding,max_identity)&&
        number(in,r.to,4294967295ULL)&&number(in,r.to_binding,max_identity)&&
        number(in,r.nonce,max_identity)&&number(in,r.revision,UINT64_MAX)&&
        number(in,r.item,65534)&&(in>>r.phase>>r.section)&&number(in,r.condition,1000)&&
        r.from&&r.to&&r.from!=r.to&&r.from_binding&&r.to_binding&&r.nonce&&r.revision&&
        csce_native_inventory::token(r.section)&&
        (r.phase=="pending"||r.phase=="offered"||r.phase=="approved"||r.phase=="declined"||
         r.phase=="cancelled"||r.phase=="expired"||r.phase=="invalidated"||r.phase=="queued"||r.phase=="delivered");
}
inline bool state(const std::string& value,Row& row){
    std::istringstream in(value);std::string op;unsigned version=0;
    return (in>>op)&&op=="NATIVEGIVESTATE"&&csce_native_inventory::number(in,version,1)&&version==1&&
        read_row(in,row)&&end(in);
}
inline bool inbox(const std::string& value,unsigned self,std::vector<Row>& rows){
    rows.clear();std::istringstream in(value);std::string op,sep;unsigned version=0,count=0;
    if(!(in>>op)||op!="NATIVEGIVEINBOX"||!self||
       !csce_native_inventory::number(in,version,1)||version!=1||
       !csce_native_inventory::number(in,count,4))return false;
    std::vector<Row> parsed;std::set<unsigned> senders;
    for(unsigned i=0;i<count;++i){
        Row r;if(!(in>>sep)||sep!="|"||!read_row(in,r)||
            (r.from!=self&&r.to!=self)||!senders.insert(r.from).second)return false;
        parsed.push_back(std::move(r));
    }
    if(!end(in))return false;
    rows=std::move(parsed);return true;
}
inline std::string decide(const Row& r,const char* action){
    if(!r.from||!r.from_binding||!r.nonce||!action)return {};
    const std::string a=action;
    if(a!="accept"&&a!="decline"&&a!="cancel"&&a!="status")return {};
    return "NATIVEGIVEDECIDE "+std::to_string(r.from)+" "+std::to_string(r.from_binding)+
        " "+std::to_string(r.nonce)+" "+a;
}
inline bool command(const std::string& s){
    if(s.empty()||s.size()>512||s.find_first_of("\r\n")!=std::string::npos||s.find('\0')!=std::string::npos)return false;
    std::istringstream in(s);std::string op,action;in>>op;
    if(op=="NATIVEGIVEINBOX")return end(in);
    if(op=="NATIVEGIVESELECT2"||op=="NATIVEGIVESELECT3"){Selection selection;return read_native_selection(in,selection)&&end(in);}
    if(op=="NATIVEGIVESELECT"){Selection selection;return read_selection(in,selection)&&end(in);}
    if(op=="NATIVEGIVEDECIDE"){
        Row r;using csce_native_inventory::number;
        return number(in,r.from,4294967295ULL)&&number(in,r.from_binding,max_identity)&&
            number(in,r.nonce,max_identity)&&(in>>action)&&end(in)&&!decide(r,action.c_str()).empty();
    }
    return false;
}
}
