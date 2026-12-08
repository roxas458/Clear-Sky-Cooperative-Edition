#include "../src/csce_netopt.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
    using namespace csce_netopt;
    Cache server,client;
    CHECK(index("WORLD")==0&&index("ZONEPUT")<0&&index("NINVACK 1")<0);
    CHECK(index("DYNREAD")<0&&index("CHECKPOINT META")<0&&index("STATE2")<0);
    const std::string first="WORLD 7 1 | "+std::string(100000,'a');
    auto reply=server.encode(0,first);
    CHECK(reply==first&&client.decode(0,reply)&&reply==first);
    reply=server.encode(0,first);
    CHECK(reply=="NETSAME"&&client.decode(0,reply)&&reply==first);
    const auto second="WORLD 8 1 | "+std::string(100000,'a');
    reply=server.encode(0,second);
    CHECK(reply==second&&client.decode(0,reply)&&reply==second);
    reply=server.encode(0,"ERR expired");
    CHECK(reply=="ERR expired"&&client.decode(0,reply));
    reply="NETSAME";CHECK(!client.decode(0,reply));
    CHECK(server.encode(0,second)==second);
    // Encoder and decoder are different connection endpoints. An encoder
    // already owns its baseline; a fresh decoder must not invent one.
    Cache another, another_client;
    reply=another.encode(0,second);CHECK(reply==second);
    auto premature=std::string("NETSAME");CHECK(!another_client.decode(0,premature));
    CHECK(another_client.decode(0,reply)&&reply==second);
    reply=another.encode(0,second);
    CHECK(reply=="NETSAME"&&another_client.decode(0,reply)&&reply==second);
    for(unsigned i=1;i<reads.size();++i){
        static const std::array<const char*,6> tags{"WORLD ","ZONE ","STORY ","INTER ","PARTY ","COOP "};
        const auto text=std::string(tags[i])+"1";
        CHECK(server.encode(i,text)==text);
        reply=text;CHECK(client.decode(i,reply));
        reply=server.encode(i,text);CHECK(reply=="NETSAME"&&client.decode(i,reply)&&reply==text);
    }
    server.clear();client.clear();reply="NETSAME";CHECK(!client.decode(0,reply));
    std::array<int,3> due{0,0,0};
    CHECK(choose_bulk(-1,due)==-1);
    CHECK(choose_bulk(0,due)==0);
    due[0]=50;CHECK(choose_bulk(0,due)==1);
    due[1]=100;CHECK(choose_bulk(0,due)==2);
    due[2]=100;CHECK(choose_bulk(20,due)==-1);
    CHECK(choose_bulk(100,due)==0);
    CHECK(sleep_ms(0)==50&&sleep_ms(10)==40&&sleep_ms(45)==5&&sleep_ms(1000)==5);
    CHECK(update_rtt(0,10000)==10000&&update_rtt(10000,18000)==11000);
    Cache v2server,v2client;
    reply=v2server.encode(0,first,true);
    CHECK(reply==first&&v2client.decode(0,reply,true));
    reply=v2server.encode(0,second,true);
    CHECK(reply.rfind("NETDELTA ",0)==0&&reply.size()<160);
    const auto patch=reply;
    Cache bad_baseline;
    auto different=first;different.back()='b';
    CHECK(bad_baseline.decode(0,different,true));
    auto damaged=patch;
    CHECK(!bad_baseline.decode(0,damaged,true));
    Cache bad_payload;damaged=first;CHECK(bad_payload.decode(0,damaged,true));
    damaged=patch;damaged[damaged.size()-2]='9';
    CHECK(!bad_payload.decode(0,damaged,true));
    CHECK(v2client.decode(0,reply,true)&&reply==second);
    reply=v2server.encode(0,second,true);
    CHECK(reply=="NETSAME"&&v2client.decode(0,reply,true)&&reply==second);
    reply=patch;CHECK(!v2client.decode(0,reply,true)); // stale generation
    reply="NETSAME";CHECK(!v2client.decode(0,reply,true));
    Cache v1;reply=first;CHECK(v1.decode(0,reply));
    reply=patch;CHECK(!v1.decode(0,reply)); // no unnegotiated patches
    reply=first;CHECK(v1.decode(0,reply,true));
    reply="NETDELTA 1 1 999 0 999 abc";CHECK(!v1.decode(0,reply,true));
    reply=first;CHECK(v1.decode(0,reply,true));
    reply="NETDELTA 18446744073709551616 0 0 0 0 ";CHECK(!v1.decode(0,reply,true));
    v2server.clear();v2client.clear();
    reply=v2server.encode(0,first,true);CHECK(v2client.decode(0,reply,true));
    const auto shorter=first.substr(0,first.size()-2000);
    reply=v2server.encode(0,shorter,true);
    CHECK(reply.rfind("NETDELTA ",0)==0&&v2client.decode(0,reply,true)&&reply==shorter);
    reply=v2server.encode(0,first,true);
    CHECK(v2client.decode(0,reply,true)&&reply==first);
    CHECK(v2server.encode(0,"ERR expired",true)=="ERR expired");
    reply="ERR expired";CHECK(v2client.decode(0,reply,true));
    CHECK(v2server.encode(0,second,true)==second);
    // Retain the old memory-bound regressions alongside v2 sequence checks.
    const std::string large="WORLD "+std::string(server_entry_limit,'x');
    CHECK(server.encode(0,large)==large&&server.entries[0].empty());
    CHECK(server.encode(0,large)==large&&server.entries[0].empty());
    reply=large;CHECK(client.decode(0,reply));
    reply="NETSAME";CHECK(client.decode(0,reply)&&reply==large);
    v2server.clear();v2client.clear();
    reply=v2server.encode(0,first,true);CHECK(v2client.decode(0,reply,true));
    reply=v2server.encode(0,large,true);
    CHECK(reply==large&&v2server.entries[0].empty()&&v2server.generation[0]==0);
    CHECK(v2client.decode(0,reply,true)&&v2client.entries[0].empty()&&v2client.generation[0]==0);
    reply=v2server.encode(0,first,true);
    CHECK(reply==first&&v2client.decode(0,reply,true)&&v2client.generation[0]==1);
    reply=v2server.encode(0,second,true);
    CHECK(reply.rfind("NETDELTA ",0)==0&&v2client.decode(0,reply,true)&&reply==second);
    InventoryPacer pacer;
    const auto now=InventoryPacer::Clock::now();
    const std::string inv="NATIVEINVPUT 0 1 marsh 0 1 0 E 65535 65535";
    CHECK(pacer.due(inv,now));
    pacer.acknowledge(inv,"OK NATIVEINV",now);
    CHECK(!pacer.due(inv,now+std::chrono::seconds(1)));
    CHECK(pacer.due(inv,now+std::chrono::seconds(2)));
    CHECK(pacer.due(inv,now-std::chrono::milliseconds(1)));
    CHECK(pacer.due(inv+" changed",now));
    CHECK(!pacer.due("CHECKPOINT COMMIT",now));
    pacer.acknowledge(inv,"ERR native_inventory_identity",now);
    CHECK(pacer.due(inv,now));
    pacer.acknowledge(inv,"OK NATIVEINV",now);pacer.clear();
    CHECK(pacer.due(inv,now));
    std::cout<<"PASS: snapshot deltas, cache invalidation, acknowledged observation pacing and bulk scheduling\n";
}
