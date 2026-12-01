#pragma once
// Private-network access policy; NOT encrypted transport or public-server security.
#include "cst_campaign_catalog.hpp"
#include <atomic>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
namespace cst_admin {
constexpr unsigned socket_limit=48, account_limit=256, event_limit=64;
inline bool token_ok(const std::string& token){
    return token.size()==64&&token.find_first_not_of("0123456789abcdef")==std::string::npos;
}
inline bool equal_token(const std::string& a,const std::string& b){
    if(!token_ok(a)||!token_ok(b))return false;
    unsigned difference=0;
    for(size_t i=0;i<64;++i)difference|=static_cast<unsigned char>(a[i]^b[i]);
    return difference==0;
}
struct Account {bool admin=false;std::string token;};
using Accounts=std::map<std::string,Account>;
inline bool parse(std::istream& in,Accounts& out){
    std::string tag,name,role,token;unsigned n;
    if(!(in>>tag>>n)||tag!="CSTACCESS1"||!n||n>account_limit)return false;
    Accounts candidate;std::set<std::string> tokens,canonical_names;bool admin=false;
    for(unsigned i=0;i<n;++i){
        if(!(in>>name>>role>>token)||!cst_catalog::name_ok(name)||name=="-"||
            (role!="admin"&&role!="player")||!token_ok(token)||
            !canonical_names.insert(cst_catalog::canonical(name)).second||
            !tokens.insert(token).second||
            !candidate.emplace(name,Account{role=="admin",token}).second)return false;
        admin|=role=="admin";
    }
    if(in>>tag||!admin)return false;
    out=std::move(candidate);return true;
}
class Gate {
    mutable std::mutex lock;
    bool enabled_=false;
    Accounts accounts;
    std::map<unsigned,std::string> joined;
    std::set<unsigned> revoked;
    std::set<std::string> blocked;
    std::deque<std::string> events;
    uint64_t seq=0;
    void log(const std::string& action,const std::string& name){
        events.push_back(std::to_string(++seq)+" "+action+" "+name);
        if(events.size()>event_limit)events.pop_front();
    }
public:
    // Called before the listener starts. Missing file is legacy mode;
    // a present but unreadable/malformed policy is always fatal.
    void configure(Accounts a){
        if(a.empty())throw std::runtime_error("Empty access policy");
        accounts=std::move(a);enabled_=true;
    }
    bool enabled()const{return enabled_;}
    bool auth(const std::string& name,const std::string& token){
        std::lock_guard<std::mutex> l(lock);
        auto it=accounts.find(name);
        const bool ok=enabled_&&it!=accounts.end()&&!blocked.count(name)&&equal_token(it->second.token,token);
        log(ok?"auth_ok":"auth_denied",ok?name:"-");return ok;
    }
    bool permits(const std::string& verified,const std::string& name){
        std::lock_guard<std::mutex> l(lock);
        return !enabled_||(!verified.empty()&&verified==name&&accounts.count(name)&&!blocked.count(name));
    }
    void enter(unsigned id,const std::string& name){
        if(!enabled_||!id)return;
        std::lock_guard<std::mutex> l(lock);joined[id]=name;
        if(blocked.count(name))revoked.insert(id);
        log("join",name);
    }
    void leave(unsigned id){
        if(!enabled_||!id)return;
        std::lock_guard<std::mutex> l(lock);
        auto it=joined.find(id);if(it!=joined.end()){log("leave",it->second);joined.erase(it);}
        revoked.erase(id);
    }
    bool denied(unsigned id){
        std::lock_guard<std::mutex> l(lock);return revoked.count(id)!=0;
    }
    std::string command(unsigned id,const std::string& verified,std::istream& in){
        std::lock_guard<std::mutex> l(lock);
        auto caller=joined.find(id);
        if(!enabled_||revoked.count(id)||(id&&caller==joined.end()))return "ERR admin_denied";
        const std::string name=id?caller->second:verified;
        auto account=accounts.find(name);
        if(account==accounts.end()||blocked.count(name))return "ERR admin_denied";
        std::string op,target,extra;
        if(!(in>>op))return "ERR admin_arguments";
        if(op=="ROLE"&&!(in>>extra))
            return account->second.admin?"ADMINROLE admin":"ADMINROLE player";
        if(!account->second.admin)return "ERR admin_denied";
        if(op=="EVENTS"&&!(in>>extra)){
            std::string out="ADMINEVENTS 1 "+std::to_string(events.size());
            for(const auto& e:events)out+=" | "+e;return out;
        }
        if(!(in>>target)||(in>>extra)||!accounts.count(target)||target==name||
            accounts.at(target).admin)return "ERR admin_target";
        if(op=="KICK"||op=="BLOCK"){
            if(op=="BLOCK")blocked.insert(target);
            bool found=false;
            for(const auto& j:joined)if(j.second==target){revoked.insert(j.first);found=true;}
            if(op=="KICK"&&!found)return "ERR admin_offline";
            log(op=="KICK"?"kick":"block",target);
            return op=="KICK"?"OK ADMIN KICK":"OK ADMIN BLOCK";
        }
        if(op=="UNBLOCK"){blocked.erase(target);log("unblock",target);return "OK ADMIN UNBLOCK";}
        return "ERR admin_arguments";
    }
};
class SocketSlots {
    std::atomic<unsigned> used{0};
public:
    bool acquire(){
        auto n=used.load();
        while(n<socket_limit){if(used.compare_exchange_weak(n,n+1))return true;}
        return false;
    }
    void release(){used.fetch_sub(1);}
};
struct Lease{
    SocketSlots& slots;bool acquired;
    explicit Lease(SocketSlots& s):slots(s),acquired(s.acquire()){}
    ~Lease(){if(acquired)slots.release();}
    Lease(const Lease&)=delete;Lease& operator=(const Lease&)=delete;
};
}
