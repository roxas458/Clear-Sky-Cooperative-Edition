#ifndef CST_INVENTORY_LEDGER_HPP
#define CST_INVENTORY_LEDGER_HPP
#include <map>
#include <string>
#include <sstream>
#include <cstdint>
#include <cmath>
#include <locale>
#include <chrono>
#include <vector>
#include <algorithm>
namespace csce_inv {
using Bag=std::map<std::string,unsigned>;
using Clock=std::chrono::steady_clock;
inline bool token(const std::string& s){return !s.empty()&&s.size()<=80&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;}
inline bool end(std::istream& s){s>>std::ws;return s.eof();}
inline bool take(Bag& b,const std::string& key,unsigned n){
    auto i=b.find(key);if(!n||i==b.end()||i->second<n)return false;
    i->second-=n;if(!i->second)b.erase(i);return true;
}
inline void add(Bag& b,const std::string& key,unsigned n){b[key]+=n;}
struct Offer {unsigned from,to;std::string item;unsigned count,price;Clock::time_point expires;};
struct Ground {unsigned id;std::string section;float x,y,z,condition;};
struct Ledger {
    uint64_t revision=1;
    unsigned next_offer=1;
    Bag cache{{"bandage",12},{"bread",8},{"medkit",6}};
    std::map<unsigned,Bag> bags;
    std::map<unsigned,unsigned> wallets;
    std::map<unsigned,Offer> offers;
    unsigned ground_host=0;
    std::string ground_map;
    std::vector<Ground> ground;
    Clock::time_point ground_at{};
    static constexpr unsigned initial_money=100;
    void join(unsigned id){bags.emplace(id,Bag{});wallets.emplace(id,initial_money);++revision;}
    void refund(const Offer& o){auto i=bags.find(o.from);if(i==bags.end())add(cache,o.item,o.count);else add(i->second,o.item,o.count);}
    void sweep(Clock::time_point now=Clock::now()){
        for(auto i=offers.begin();i!=offers.end();){if(now>=i->second.expires){refund(i->second);i=offers.erase(i);++revision;}else ++i;}
    }
    void leave(unsigned id){
        for(auto i=offers.begin();i!=offers.end();){if(i->second.from==id||i->second.to==id){refund(i->second);i=offers.erase(i);}else ++i;}
        auto i=bags.find(id);if(i!=bags.end()){for(auto& x:i->second)add(cache,x.first,x.second);bags.erase(i);}
        wallets.erase(id);++revision;if(ground_host==id)clear_ground();
    }
    void clear_ground(){ground_host=0;ground_map.clear();ground.clear();ground_at={};}
    std::string scan(unsigned id,unsigned host,const std::string& map,std::istream& in){
        if(!host||id!=host)return "ERR host_only";
        std::string scope;unsigned n;
        if(!(in>>scope>>n)||scope!=map||!token(scope)||n>32)return "ERR invalid_scan";
        std::vector<Ground> rows;std::map<unsigned,bool> seen;
        for(unsigned j=0;j<n;++j){Ground g;
            if(!(in>>g.id>>g.section>>g.x>>g.y>>g.z>>g.condition)||!g.id||g.id>65536||!token(g.section)||
                !std::isfinite(g.x)||!std::isfinite(g.y)||!std::isfinite(g.z)||std::abs(g.x)>100000||std::abs(g.y)>100000||std::abs(g.z)>100000||
                !std::isfinite(g.condition)||g.condition<0||g.condition>1||!seen.emplace(g.id,true).second)return "ERR invalid_scan";
            rows.push_back(std::move(g));
        }
        if(!end(in))return "ERR invalid_scan";
        ground_host=id;ground_map=scope;ground=std::move(rows);ground_at=Clock::now();return "OK INVSCAN";
    }
    std::string ground_view(unsigned host,const std::string& map)const{
        std::ostringstream s;s.imbue(std::locale::classic());s<<"GROUND";
        if(host&&ground_host==host&&map==ground_map&&Clock::now()-ground_at<std::chrono::seconds(4)){
            s<<' '<<map<<' '<<ground.size();for(const auto& g:ground)s<<" | G "<<g.id<<' '<<g.section<<' '<<g.x<<' '<<g.y<<' '<<g.z<<' '<<g.condition;
        }else s<<" - 0";
        return s.str();
    }
    std::string view(unsigned id){
        sweep();std::ostringstream s;s<<"INV "<<revision<<" self="<<id<<" credits="<<wallets.at(id);
        for(const auto& row:cache)s<<" | C "<<row.first<<' '<<row.second;
        for(const auto& row:bags.at(id))s<<" | B "<<row.first<<' '<<row.second;
        for(const auto& row:offers)if(row.second.from==id||row.second.to==id){
            const auto& o=row.second;s<<" | O "<<row.first<<' '<<o.from<<' '<<o.to<<' '<<o.item<<' '<<o.count<<' '<<o.price;
        }
        return s.str();
    }
    template<class Nearby> std::string act(unsigned id,unsigned host,std::istream& in,Nearby nearby){
        sweep();uint64_t rev;std::string op;
        if(!(in>>rev>>op))return "ERR invalid_inv";
        if(!host)return "ERR wait_host";
        if(rev!=revision)return "ERR stale_inventory";
        if(!bags.count(id))return "ERR no_inventory";
        auto& bag=bags.at(id);
        if(op=="take"||op=="put"){
            std::string item;unsigned n;
            if(!(in>>item>>n)||!token(item)||!n||n>100||!end(in))return "ERR invalid_inv";
            Bag& from=op=="take"?cache:bag;Bag& to=op=="take"?bag:cache;
            if(!take(from,item,n))return "ERR insufficient_items";
            add(to,item,n);
        }else if(op=="offer"){
            unsigned to,n,price;std::string item;
            if(!(in>>to>>item>>n>>price)||!token(item)||!n||n>100||price>400||!end(in)||id==to||!bags.count(to))return "ERR invalid_offer";
            if(!nearby(id,to))return "ERR not_nearby";
            if(offers.size()>=16)return "ERR offer_limit";
            if(!take(bag,item,n))return "ERR insufficient_items";
            offers.emplace(next_offer++,Offer{id,to,item,n,price,Clock::now()+std::chrono::seconds(60)});
        }else if(op=="accept"||op=="cancel"){
            unsigned oid;if(!(in>>oid)||!end(in))return "ERR invalid_offer";
            auto i=offers.find(oid);if(i==offers.end())return "ERR no_offer";
            auto o=i->second;
            if(op=="accept"){
                if(o.to!=id)return "ERR not_recipient";
                if(!nearby(o.from,id))return "ERR not_nearby";
                if(wallets.at(id)<o.price)return "ERR insufficient_credits";
                wallets.at(id)-=o.price;wallets.at(o.from)+=o.price;add(bag,o.item,o.count);
            }else{
                if(o.from!=id&&o.to!=id)return "ERR not_participant";
                refund(o);
            }
            offers.erase(i);
        }else return "ERR invalid_inv";
        ++revision;return "OK INV "+std::to_string(revision);
    }
};
}
#endif
