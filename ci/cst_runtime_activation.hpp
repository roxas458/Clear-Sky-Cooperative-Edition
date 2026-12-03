#pragma once
#include <string>

namespace cst_runtime {
enum class Phase { Legacy, Armed, Paused, Claimed, Started, Invalid };
struct Config {
    std::string role,ip,name,ticket;
};
inline bool valid_ipv4(const std::string& value){
    if(value.empty()||value.size()>15||value=="0.0.0.0"||value=="255.255.255.255")return false;
    unsigned parts=0;std::size_t start=0;
    for(;;){
        const auto end=value.find('.',start);
        const auto len=(end==std::string::npos?value.size():end)-start;
        if(!len||len>3||(len>1&&value[start]=='0'))return false;
        unsigned n=0;
        for(std::size_t i=start;i<start+len;++i){
            if(value[i]<'0'||value[i]>'9')return false;
            n=n*10+unsigned(value[i]-'0');
        }
        if(n>255)return false;
        ++parts;
        if(end==std::string::npos)return parts==4;
        if(parts>=4)return false;
        start=end+1;
    }
}
inline bool valid(const Config& c){
    return (c.role=="lan_host"||c.role=="lan_guest")&&valid_ipv4(c.ip)&&
        !c.name.empty()&&c.name.size()<=48&&
        c.name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos&&
        c.ticket.size()==64&&c.ticket.find_first_not_of("0123456789abcdef")==std::string::npos;
}
inline bool same(const Config& a,const Config& b){
    return a.role==b.role&&a.ip==b.ip&&a.name==b.name&&a.ticket==b.ticket;
}
// The main menu and the level hook use the same process-local controller.
// This controller intentionally does not remount data directories or
// hot-swap an existing bridge. The server still validates/consumes the ticket.
class Activation {
    Phase phase_=Phase::Legacy;
    Config config_;
public:
    Phase phase()const{return phase_;}
    bool managed()const{return phase_!=Phase::Legacy;}
    bool can_toggle()const{return phase_==Phase::Armed||phase_==Phase::Paused;}
    void initialize(bool managed,const Config& config){
        if(!managed)return;
        config_=config;
        phase_=valid(config_)?Phase::Armed:Phase::Invalid;
    }
    bool toggle(){
        if(phase_==Phase::Armed){phase_=Phase::Paused;return true;}
        if(phase_==Phase::Paused){phase_=Phase::Armed;return true;}
        return false;
    }
    bool permit(const Config& actual,bool world_ready){
        if(phase_==Phase::Legacy)return true;
        if(phase_==Phase::Invalid||phase_==Phase::Paused||!world_ready)return false;
        if(!same(config_,actual)){phase_=Phase::Invalid;return false;}
        if(phase_==Phase::Armed)phase_=Phase::Claimed;
        return phase_==Phase::Claimed||phase_==Phase::Started;
    }
    void bridge_started(){if(phase_==Phase::Claimed)phase_=Phase::Started;}
    const char* status()const{
        switch(phase_){
        case Phase::Legacy:return "Legacy network startup";
        case Phase::Armed:return "Network armed - load campaign";
        case Phase::Paused:return "Network paused before startup";
        case Phase::Claimed:return "Network startup requested";
        case Phase::Started:return "Bridge started - session locked";
        case Phase::Invalid:return "Invalid activation - return to menu";
        }
        return "Unknown activation";
    }
};
}
