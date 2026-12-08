#pragma once
#include <array>
#include <string>
#include <cmath>
#include "csce_native_model.hpp"
#include "csce_pre_session.hpp"

namespace csce_lobby_table {
using Cells=std::array<std::string,4>;
// CUIScrollView traverses children backwards when its original XML
// enables vertical flip. Reverse insertion, not logical action indices.
inline std::size_t insertion_index(std::size_t i,std::size_t count,bool flip){
    return i<count&&flip?count-1-i:i;
}
struct Rect {float x=0,y=0,w=0,h=0;};
struct Layout {std::array<Rect,4> cells{};float height=0;unsigned count=0;};
// Measured in original game UI coordinates. Narrow menus use two lines
// instead of squeezing all fields into unreadable columns.
inline Layout layout(bool servers,float width,float row){
    Layout out;
    if(!std::isfinite(width)||!std::isfinite(row)||width<100||row<10)return out;
    out.count=servers?4:3;
    out.height=row;
    const float gap=4;
    auto cell=[&](unsigned i,float from,float to,float y){
        out.cells[i]={from*width+gap,y,to*width-from*width-2*gap,row};
    };
    if(servers&&width<550){
        out.height=2*row;
        cell(0,0,.58f,0);cell(2,.58f,1,0);
        cell(1,0,.58f,row);cell(3,.58f,1,row);
    }else if(!servers&&width<350){
        out.height=2*row;
        cell(0,0,1,0);cell(1,0,.5f,row);cell(2,.5f,1,row);
    }else if(servers){
        cell(0,0,.29f,0);cell(1,.29f,.60f,0);cell(2,.60f,.75f,0);cell(3,.75f,1,0);
    }else{
        cell(0,0,.46f,0);cell(1,.46f,.70f,0);cell(2,.70f,1,0);
    }
    return out;
}
inline Cells member(const csce_pre::View& v,std::size_t index){
    if(index<v.members.size()){
        const auto& m=v.members[index];
        return {m.name,m.id==v.host?(m.id==v.self?"Host (you)":"Host"):(m.id==v.self?"You":"Guest"),
                m.entered?"Entering":m.ready?"Ready":"Waiting",""};
    }
    return {index<v.slots?"Empty slot":"-","-","-",""};
}
inline Cells server(const std::string& ip,const csce_native::ServerRow* s,bool probing){
    if(probing)return {ip,"-","-","Checking"};
    if(!s||s->ip!=ip)return {ip,"-","-","Not checked"};
    if(!s->slots)return {ip,"-","-",csce_native::server_state(s->code)};
    return {ip,s->campaign.empty()?"-":s->campaign,
        std::to_string(s->players)+"/"+std::to_string(s->slots),
        s->code==0?std::to_string(s->ms)+" ms":csce_native::server_state(s->code)};
}
inline unsigned ready(const csce_pre::View& v){unsigned n=0;for(const auto& m:v.members)if(m.ready)++n;return n;}
inline std::string room_summary(const csce_pre::View& v){
    if(!v.self||!v.slots)return "-";
    return std::to_string(v.members.size())+"/"+std::to_string(v.slots)+" | "+
        std::to_string(ready(v))+"/"+std::to_string(v.members.size());
}
}
