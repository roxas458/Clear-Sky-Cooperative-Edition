#pragma once
#include "csce_session.hpp"
namespace csce_authority {
// All methods run under the server world mutex. No client can allocate ownership.
struct Scope {
    uint64_t epoch=0, revision=0;
    unsigned owner=0;
    std::string map;
    void reset(){++epoch;revision=0;owner=0;map.clear();}
    void remove(unsigned id){if(id&&id==owner)reset();}
    void sync(unsigned host,const std::string& location){
        const bool loaded=host&&csce_sync::token(location)&&location!="-";
        if(!loaded){if(owner||!map.empty())reset();return;}
        if(owner==host&&map==location)return;
        reset();owner=host;map=location;
    }
    bool matches(uint64_t e,uint64_t r)const{return owner&&!map.empty()&&e==epoch&&r==revision;}
    std::string snapshot(const csce_sync::Session& session,
                         const std::map<std::string,unsigned>& locations,
                         csce_sync::Clock::time_point now=csce_sync::Clock::now())const{
        std::ostringstream out;out.imbue(std::locale::classic());
        out<<std::setprecision(9)<<"AUTH 1 "<<epoch<<' '<<revision<<' '<<owner<<' '<<(map.empty()?"-":map);
        auto age=std::chrono::duration_cast<std::chrono::milliseconds>(now-session.env_at).count();
        if(owner&&session.owner==owner&&session.env.map==map&&!map.empty()&&age>=0&&age<=4000){
            out<<" 1 "<<age<<' '<<session.env.time<<' '<<session.env.factor<<' '<<session.env.weather<<' '<<session.env.fx;
        }else out<<" 0 0 0 0 - 0";
        for(const auto& row:locations)out<<" | L "<<row.first<<' '<<row.second;
        return out.str();
    }
    std::string apply(csce_sync::Session& session,unsigned id,unsigned host,
                      const std::string& line,const std::string& location,
                      csce_sync::Clock::time_point now=csce_sync::Clock::now()){
        csce_sync::Player p;csce_sync::Environment e;bool has=false;
        if(!csce_sync::token(location)||location=="-"||!csce_sync::parse_update(line,p,e,has))return "ERR invalid_coop";
        auto response=session.apply(id,host,line,location,now);
        if(has&&response.rfind("COOP ",0)==0)++revision;
        return response;
    }
};
inline bool number(const std::string& s,uint64_t& value){
    if(s.empty()||s.size()>20||s.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{value=std::stoull(s);return true;}catch(...){return false;}
}
}
