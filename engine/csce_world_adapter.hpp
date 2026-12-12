#pragma once
// Portable capture and read-only replica logic. No engine pointers cross the network.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "csce_npc_detail.hpp"
namespace csce_adapter {
constexpr unsigned limit=2048, capacity=2u*1024u*1024u;
struct Entity {unsigned id=0; std::string kind,level,group; float x=0,y=0,z=0; unsigned alive=1; csce_detail::Detail detail{};};
inline bool token(const std::string& s) {return !s.empty()&&s.size()<=48&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;}
inline bool coord(float f) {return std::isfinite(f)&&std::abs(f)<=100000;}
inline bool valid(const Entity& e) {return e.id&&e.id<=1000000000&&(e.kind=="npc"||e.kind=="mutant")&&token(e.level)&&token(e.group)&&coord(e.x)&&coord(e.y)&&coord(e.z)&&e.alive<=1&&csce_detail::valid(e.detail);}
inline std::string capture(const std::string& level,uint64_t time,std::vector<Entity> entities) {
    if(!token(level)||time>9999999999999999ULL) return {};
    std::map<unsigned,Entity> selected;
    for(auto& e:entities) if(valid(e)&&e.level==level) selected[e.id]=std::move(e);
    // Never silently publish a truncated snapshot as a full replacement.
    if(selected.size()>limit) return {};
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(9)<<"WBEGIN\nWMETA "<<time<<" unknown\n";
    for(const auto& item:selected) {const auto& e=item.second;out<<"WENTITY "<<e.id<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive; csce_detail::write(out,e.detail);out<<'\n';}
    out<<"WCOMMIT";auto text=out.str();return text.size()<capacity-8?text:std::string{};
}
struct Changes {unsigned added=0,removed=0,updated=0;};
struct Replica {
    unsigned owner=0; uint64_t revision=0;std::string level;
    std::map<unsigned,Entity> records;
    std::string last_wire;
    void clear(){owner=0;revision=0;level.clear();records.clear();last_wire.clear();}
    bool apply(std::string_view text,const std::string& map,Changes& changes) {
        changes={};if(text.empty()||text.size()>=capacity||!token(map))return false;
        // The game polls twice as often as the host publishes. Identical
        // bytes do not replace records or advance the authority revision.
        if(level==map&&text==std::string_view(last_wire))return true;
        std::istringstream input{std::string(text)};std::string part,label,weather;uint64_t rev=0,time=0;unsigned host=0;
        if(!std::getline(input,part,'|'))return false;
        std::istringstream header(part);header.imbue(std::locale::classic());
        if(!(header>>label>>rev>>host>>time>>weather)||label!="WORLD"||!token(weather)||!(header>>std::ws).eof())return false;
        if(level==map&&owner==host&&rev<=revision&&!last_wire.empty())return false;
        std::map<unsigned,Entity> next;std::set<unsigned> ids;unsigned n=0;
        while(std::getline(input,part,'|')) {
            std::istringstream row(part);row.imbue(std::locale::classic());if(!(row>>label))return false;
            if(label=="E") {Entity e;if(!(row>>e.id>>e.kind>>e.level>>e.group>>e.x>>e.y>>e.z>>e.alive)||!csce_detail::read(row,e.detail)||!valid(e)||++n>limit||!host||!ids.insert(e.id).second)return false;
                if(e.level==map&&!next.emplace(e.id,e).second)return false;
            } else if(label=="S") {unsigned id;std::string faction,l,p;if(!(row>>id>>faction>>l>>p)||!id||!token(faction)||!token(l)||!token(p)||!(row>>std::ws).eof())return false;}
            else if(label=="G") {std::string f;unsigned count;if(!(row>>f>>count)||!token(f)||!(row>>std::ws).eof())return false;}
            else return false;
        }
        if(owner!=host||level!=map) {changes.removed=static_cast<unsigned>(records.size());changes.added=static_cast<unsigned>(next.size());}
        else {for(const auto& p:records)if(!next.count(p.first))++changes.removed;
            for(const auto& p:next) {auto old=records.find(p.first);if(old==records.end())++changes.added;else {const auto& a=old->second;const auto& b=p.second;if(a.x!=b.x||a.y!=b.y||a.z!=b.z||a.alive!=b.alive||a.kind!=b.kind||a.group!=b.group||!csce_detail::equal(a.detail,b.detail))++changes.updated;}}}
        last_wire.assign(text.data(),text.size());
        owner=host;revision=rev;level=map;records=std::move(next);return true;
    }
};
}
