#pragma once
// Isolated loopback-only replication experiment, never a gameplay JOIN.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>
namespace csce_lab {
using Clock=std::chrono::steady_clock;
constexpr unsigned max_slots=32, max_nearby=16;
inline unsigned slots(const std::string& s){return s=="8"?8:s=="16"?16:s=="32"?32:0;}
inline bool token(const std::string& s){
    return !s.empty()&&s.size()<=48&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool number(const std::string& s,uint64_t& n){
    if(s.empty()||s.size()>20||s.find_first_not_of("0123456789")!=std::string::npos)return false;
    try{n=std::stoull(s);return true;}catch(...){return false;}
}
inline bool end(std::istream& s){return bool((s>>std::ws).eof());}
inline bool coord(float x){return std::isfinite(x)&&std::abs(x)<=100000.f;}
struct Peer {
    std::string name,map;
    float x=0,y=0,z=0;
    uint64_t seq=0;
    Clock::time_point at{},last_request{};
    unsigned credit=40;
};
class Room {
    std::mutex mutex;
    unsigned capacity=0,next=1;
    uint64_t revision=0;
    std::map<unsigned,Peer> peers;
    bool budget(Peer& p,Clock::time_point now){
        if(p.last_request==Clock::time_point{}||now-p.last_request>=std::chrono::seconds(1)){
            p.last_request=now;p.credit=40;
        }
        if(!p.credit)return false;
        --p.credit;return true;
    }
    static bool fresh(const Peer& p,Clock::time_point now){
        return p.seq&&now>=p.at&&now-p.at<=std::chrono::seconds(3);
    }
    std::string snapshot(unsigned id,unsigned count,float radius,Clock::time_point now){
        const auto& self=peers.at(id);
        if(!fresh(self,now))return "ERR lab_pose_required";
        struct Near {double distance;unsigned id;const Peer* peer;};
        std::vector<Near> nearby;
        for(const auto& item:peers){
            const auto& p=item.second;
            if(item.first==id||!fresh(p,now)||p.map!=self.map)continue;
            double dx=double(p.x)-self.x,dy=double(p.y)-self.y,dz=double(p.z)-self.z;
            double d=dx*dx+dy*dy+dz*dz;
            if(d<=double(radius)*radius)nearby.push_back({d,item.first,&p});
        }
        std::sort(nearby.begin(),nearby.end(),[](const Near& a,const Near& b){
            return a.distance!=b.distance?a.distance<b.distance:a.id<b.id;
        });
        if(nearby.size()>count)nearby.resize(count);
        std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)
          <<"LABSTATE 1 "<<revision<<' '<<self.seq<<' '<<self.map<<' '<<nearby.size();
        for(const auto& item:nearby){const auto& p=*item.peer;
            s<<" | "<<item.id<<' '<<p.name<<' '<<p.seq<<' '<<p.x<<' '<<p.y<<' '<<p.z;
        }
        return s.str();
    }
public:
    // Called once before any worker is started.
    void configure(unsigned n){capacity=n;}
    void leave(unsigned& id){
        std::lock_guard<std::mutex> lock(mutex);
        if(peers.erase(id))++revision;
        id=0;
    }
    std::string request(unsigned& id,const std::string& line,Clock::time_point now=Clock::now()){
        std::lock_guard<std::mutex> lock(mutex);
        if(!capacity)return "ERR lab_disabled";
        if(line.size()>512)return "ERR lab_arguments";
        std::istringstream in(line);in.imbue(std::locale::classic());std::string op;
        if(!(in>>op))return "ERR lab_arguments";
        auto found=peers.find(id);
        if(id&&found==peers.end())return "ERR lab_identity";
        if(id&&!budget(found->second,now))return "ERR lab_rate";
        if(op=="LABINFO"&&end(in)){
            unsigned active=0;for(const auto& p:peers)if(fresh(p.second,now))++active;
            return "LABINFO 1 "+std::to_string(capacity)+" "+std::to_string(peers.size())+" "+
                std::to_string(active)+" "+std::to_string(revision);
        }
        if(op=="LABJOIN"){
            std::string name;
            if(id||!(in>>name)||!token(name)||!end(in))return "ERR lab_arguments";
            if(peers.size()>=capacity||next==0)return "ERR lab_full";
            for(const auto& p:peers)if(p.second.name==name)return "ERR lab_name_in_use";
            id=next++;Peer p;p.name=name;peers.emplace(id,std::move(p));++revision;
            return "OK LABJOIN "+std::to_string(id);
        }
        if(!id)return "ERR lab_join_required";
        auto& self=found->second;
        if(op=="LABPOSE"){
            std::string seq,map;uint64_t n;float x,y,z;
            if(!(in>>seq>>map>>x>>y>>z)||!end(in)||!number(seq,n)||!n||
                !token(map)||map=="-"||!coord(x)||!coord(y)||!coord(z))return "ERR lab_arguments";
            if(n<=self.seq)return "ERR lab_sequence";
            self.seq=n;self.map=map;self.x=x;self.y=y;self.z=z;self.at=now;++revision;
            return "OK LABPOSE "+std::to_string(n);
        }
        if(op=="LABREAD"){
            std::string raw;uint64_t count;float radius;
            if(!(in>>raw>>radius)||!end(in)||!number(raw,count)||!count||count>max_nearby||
               !std::isfinite(radius)||radius<1||radius>1000)return "ERR lab_arguments";
            return snapshot(id,static_cast<unsigned>(count),radius,now);
        }
        return "ERR lab_command";
    }
};
struct Connection {
    Room& room;unsigned id=0;
    Clock::time_point prejoin_at{};
    unsigned prejoin_credit=8;
    explicit Connection(Room& r):room(r){}
    ~Connection(){if(id)room.leave(id);}
    std::string request(const std::string& line,Clock::time_point now=Clock::now()){
        if(!id){
            if(prejoin_at==Clock::time_point{}||now-prejoin_at>=std::chrono::seconds(1)){
                prejoin_at=now;prejoin_credit=8;
            }
            if(!prejoin_credit)return "ERR lab_rate";
            --prejoin_credit;
        }
        return room.request(id,line,now);
    }
    Connection(const Connection&)=delete;
    Connection& operator=(const Connection&)=delete;
};
}
