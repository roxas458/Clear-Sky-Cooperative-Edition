#pragma once
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>
#include <iomanip>
#include <string>
#include <locale>
#include <chrono>
#include "csce_npc_detail.hpp"
namespace csce {
inline constexpr unsigned entity_limit=2048;
inline constexpr unsigned world_capacity=2u*1024u*1024u;
inline constexpr unsigned wire_capacity=4u*1024u*1024u;
inline bool world_token(const std::string& s) {
    if(s.empty()||s.size()>48) return false;
    for(char c:s) if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')) return false;
    return true;
}
inline bool world_end(std::istringstream& s) {s>>std::ws; return s.eof();}
inline bool world_coord(float x) {return std::isfinite(x)&&std::abs(x)<=100000;}
struct Entity {unsigned id=0; std::string kind,level,group; float x=0,y=0,z=0; unsigned alive=1; csce_detail::Detail detail{};};
struct Squad {unsigned id=0; std::string faction,level,point;};
struct Snapshot {
    uint64_t revision=0; unsigned owner=0; uint64_t game_time=0; std::string weather="unknown";
    std::map<unsigned,Entity> entities;
    std::map<unsigned,Squad> squads;
    std::map<std::string,unsigned> factions;
};
// Complete replacement transactions; an incomplete transaction is never visible.
struct WorldState {
    Snapshot live, staged; bool active=false,meta=false;
    uint64_t serial=0;
    // One immutable wire image per committed revision. Staging and failed
    // writes must never change what other participants can read.
    std::string serialized;
    bool valid_scope(const std::string& map) const {
        for(const auto& row:staged.entities)
            if(row.second.detail.present&&row.second.level!=map)return false;
        return true;
    }
    std::chrono::steady_clock::time_point committed_at{};
    bool expired() const {return live.owner && std::chrono::steady_clock::now()-committed_at>std::chrono::seconds(5);}
    void host_changed() {serialized.clear();active=false;meta=false;staged={};live={};live.revision=++serial;}
    std::string command(unsigned id,unsigned host,const std::string& op,std::istringstream& in) {
        if(op=="WORLD" && world_end(in)) {
            if(expired()) host_changed();
            if(!serialized.empty())return serialized;
            std::ostringstream out; out.imbue(std::locale::classic()); out<<std::setprecision(9)<<"WORLD "<<live.revision<<' '<<live.owner<<' '<<live.game_time<<' '<<live.weather;
            for(const auto& [key,e]:live.entities) {out<<" | E "<<key<<' '<<e.kind<<' '<<e.level<<' '<<e.group<<' '<<e.x<<' '<<e.y<<' '<<e.z<<' '<<e.alive; csce_detail::write(out,e.detail);}
            for(const auto& [key,s]:live.squads) out<<" | S "<<key<<' '<<s.faction<<' '<<s.level<<' '<<s.point;
            for(const auto& [key,n]:live.factions) out<<" | G "<<key<<' '<<n;
            serialized=out.str();
            return serialized;
        }
        if(op!="WBEGIN"&&op!="WMETA"&&op!="WENTITY"&&op!="WSQUAD"&&op!="WFACTION"&&op!="WCOMMIT"&&op!="WABORT") return "ERR unknown_command";
        if(id!=host) return "ERR host_only";
        if(op=="WBEGIN"&&world_end(in)) {staged={};active=true;meta=false;return "OK WBEGIN";}
        if(op=="WABORT"&&world_end(in)) {active=false;meta=false;staged={};return "OK WABORT";}
        if(!active) return "ERR no_transaction";
        if(op=="WMETA") {
            uint64_t t; std::string time,w;
            if(!(in>>time>>w)||!world_end(in)||!world_token(w)||time.empty()||time.size()>16||time.find_first_not_of("0123456789")!=std::string::npos) return "ERR invalid_meta";
            t=std::stoull(time); staged.game_time=t;staged.weather=w;meta=true;return "OK WMETA";
        }
        if(op=="WENTITY") {
            Entity e;
            if(!(in>>e.id>>e.kind>>e.level>>e.group>>e.x>>e.y>>e.z>>e.alive)||!csce_detail::read(in,e.detail)||!e.id||e.id>1000000000|| (e.kind!="npc"&&e.kind!="mutant")||!world_token(e.level)||!world_token(e.group)||!world_coord(e.x)||!world_coord(e.y)||!world_coord(e.z)||e.alive>1) return "ERR invalid_entity";
            if(staged.entities.size()>=entity_limit&&!staged.entities.count(e.id)) return "ERR entity_limit";
            staged.entities[e.id]=e;return "OK WENTITY";
        }
        if(op=="WSQUAD") {
            Squad s;
            if(!(in>>s.id>>s.faction>>s.level>>s.point)||!world_end(in)||!s.id||s.id>1000000000||!world_token(s.faction)||!world_token(s.level)||!world_token(s.point)) return "ERR invalid_squad";
            if(staged.squads.size()>=8&&!staged.squads.count(s.id)) return "ERR squad_limit";
            staged.squads[s.id]=s;return "OK WSQUAD";
        }
        if(op=="WFACTION") {
            std::string name; unsigned n;
            if(!(in>>name>>n)||!world_end(in)||!world_token(name)||n>1000000) return "ERR invalid_faction";
            if(staged.factions.size()>=8&&!staged.factions.count(name)) return "ERR faction_limit";
            staged.factions[name]=n;return "OK WFACTION";
        }
        if(op=="WCOMMIT"&&world_end(in)) {
            if(!meta) return "ERR missing_meta";
            serialized.clear();
            staged.owner=id;staged.revision=++serial;live=std::move(staged);committed_at=std::chrono::steady_clock::now();staged={};active=false;meta=false;return "OK WCOMMIT";
        }
        return "ERR invalid_world_command";
    }
};
}
