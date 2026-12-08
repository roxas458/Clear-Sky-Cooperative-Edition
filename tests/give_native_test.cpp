#include "../src/csce_give_save.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <map>
#include <vector>

// The same frame code as the engine uses, driven with delayed client/server
// object visibility. No engine binary or live game is involved in this test.
using u16=std::uint16_t;
using Time=std::chrono::steady_clock::time_point;
struct Entity {
    unsigned ID_Parent=0;
    std::string label,s_name;
    std::vector<u16> children;
    float m_fCondition=1;
    const char* name_replace()const{return label.c_str();}
};
using CSE_ALifeInventoryItem=Entity;
struct CInventoryItem {
    csce_delivery::Item data;
    unsigned destroys=0;
    CInventoryItem& object(){return *this;}
    void DestroyObject(){++destroys;}
    void SetCondition(float value){data.condition(value);}
};
struct CActor {
    csce_delivery::Cursor cst_give_cursor;
    uint64_t incarnation=1;
    struct Inventory {std::vector<int> m_all; } bag;
    unsigned ID()const{return 0;}
    bool g_Alive()const{return true;}
    bool Local()const{return true;}
    bool IsTalking()const{return false;}
    bool IsTrading()const{return false;}
    unsigned Position()const{return 0;}
    unsigned level_vertex_id()const{return 7;}
    CActor& ai_location(){return *this;}
    Inventory& inventory(){return bag;}
    uint64_t cst_incarnation()const{return incarnation;}
};
struct CLevel {
    struct Registry {
        std::map<u16,Entity> rows;
        Entity* ID_to_entity(u16 id){auto it=rows.find(id);return it==rows.end()?nullptr:&it->second;}
    } registry;
    Registry* Server=&registry;
    struct Clients {
        std::map<u16,CInventoryItem> rows;
        CInventoryItem* net_Find(u16 id){auto it=rows.find(id);return it==rows.end()?nullptr:&it->second;}
    } Objects;
    CActor* actor;
    bool game_configured=true;
    unsigned spawns=0;
    CActor* CurrentControlEntity(){return actor;}
    explicit CLevel(CActor& a):actor(&a){registry.rows[0]={};}
};
template<class T,class U>T smart_cast(U* value){return static_cast<T>(value);}
bool cst_give_item(CLevel&,CActor&,CInventoryItem& item,csce_delivery::Item& out){out=item.data;return out.valid();}
u16 cst_give_spawn(CLevel& level,const csce_delivery::Item& item,const char* marker,unsigned,unsigned,u16){
    ++level.spawns;
    level.registry.rows[7]={0,marker,item.section,{},item.condition()};
    level.registry.rows[0].children.push_back(7);
    return 7;
}
struct Context{
    bool managed()const{return true;}
    Context& level_graph(){return *this;}
    Context* get_level_graph(){return this;}
    bool valid_vertex_id(unsigned vertex){return vertex==7;}
};
Context& ai(){static Context c;return c;}
namespace csce_runtime {Context& controller(){return ai();}}
bool cst_profile_verified(){return true;}
bool IsGameTypeSingle(){return true;}
void Msg(const char*,unsigned,unsigned){}
std::string incoming,submitted;
int exchange(const char* command,char* output,unsigned capacity){
    submitted=command;
    const auto n=std::snprintf(output,capacity,"%s",incoming.c_str());
    incoming.clear();return n;
}
struct Hook {
    int (*world_role)()=[](){return 1;};
    bool inv_scan_submit=true;
    bool stash_busy()const{return false;}
#include "../upstream/src/xrGame/csce_give_native.inc"
};
void save_reload(CActor& a){
    auto f=csce_delivery::encode_footer(a.cst_give_cursor);
    std::vector<unsigned char> data(91,0x24);
    data.insert(data.end(),f.begin(),f.end());
    a.cst_give_cursor={};++a.incarnation;
    assert(csce_delivery::load_footer(data.data(),data.size(),a.cst_give_cursor)==91);
    assert(a.cst_give_cursor.valid());
}
int main(){
    using namespace csce_delivery;
    assert(reply_matches("poll A","poll A",true));
    assert(!reply_matches("poll A","receipt A",true));
    assert(!reply_matches("receipt B","receipt A",true));
    assert(!reply_matches("poll A","poll A",false));
    assert(!reply_matches("","",true));
    DebitAttempt attempt;
    assert(attempt.claim(17,1,1,3));
    assert(!attempt.claim(17,1,1,3));
    assert(!attempt.claim(17,1,1,4));
    assert(attempt.claim(17,2,1,3)); // validated replay after a new incarnation
    assert(attempt.claim(17,2,2,3));
    assert(!attempt.claim(0,2,3,3));
    assert(!attempt.claim(17,2,3,65535));
    Cursor cursor{17,1,1,2,7};
    const std::string legacy="old native and script bytes";
    assert(load_footer(legacy.data(),legacy.size(),cursor)==legacy.size()&&!cursor.scope);
    auto broken=encode_footer({17,1,1,2,7});
    broken[16]^=2;
    assert(load_footer(broken.data(),broken.size(),cursor)==0&&!cursor.valid());
    CActor actor;CLevel level(actor);Hook hook;
    hook.give_exchange=exchange;
    auto now=Time{};
    auto frame=[&](const std::string& reply){
        now+=std::chrono::seconds(1);incoming=reply;hook.give_frame(level,actor,now);
    };
    Item item{"bandage","bandage0003",0};item.condition(.75f);
    Work work{0,1,1,actor.incarnation,17,true,{1,2,3,item,0}};
    frame(work.encode()); // Never infer a debit from an absent item.
    assert(!actor.cst_give_cursor.pending&&hook.give_receipt.empty());
    level.registry.rows[3]={};level.Objects.rows[3].data=item;
    level.Objects.rows[3].data.name="another_bandage";
    frame(work.encode());assert(level.Objects.rows[3].destroys==0);
    level.Objects.rows[3].data=item;frame(work.encode());
    assert(level.Objects.rows[3].destroys==1&&actor.cst_give_cursor.pending==1);
    // Client and server may still expose the same object after destruction
    // was requested. A repeated work grant must not queue a second delete.
    frame(work.encode());frame(work.encode());
    assert(level.Objects.rows[3].destroys==1&&actor.cst_give_cursor.pending==1);
    save_reload(actor);work.incarnation=actor.incarnation;
    level.Objects.rows.erase(3);
    frame(work.encode());assert(hook.give_receipt.empty());
    level.registry.rows.erase(3);
    frame(work.encode());assert(!hook.give_receipt.empty());
    frame("ACK wrong");assert(!actor.cst_give_cursor.last);
    frame("ACK "+hook.give_receipt);assert(actor.cst_give_cursor.last==1);
    frame(work.encode());assert(!actor.cst_give_cursor.pending);

    actor.cst_give_cursor={};++actor.incarnation;
    work.debit=false;work.slot=2;work.incarnation=actor.incarnation;
    frame(work.encode());frame(work.encode());
    assert(level.spawns==1&&actor.cst_give_cursor.object==7&&hook.give_receipt.empty());
    save_reload(actor);frame(work.encode());assert(hook.give_receipt.empty());
    work.incarnation=actor.incarnation;
    frame(work.encode());assert(level.spawns==1);
    Item received=item;received.name=marker(work.scope,work.serial);received.condition(1.f);
    level.Objects.rows[7].data=received;frame(work.encode());
    assert(level.Objects.rows[7].data.bits==item.bits&&hook.give_receipt.empty());
    frame(work.encode());assert(hook.give_receipt.find(received.name)!=std::string::npos);
    // Crash after the server commits but before the matching ACK reaches the actor.
    save_reload(actor);work.incarnation=actor.incarnation;work.recorded=true;
    level.Objects.rows.erase(7);
    frame(work.encode());assert(actor.cst_give_cursor.last==1&&level.spawns==1);
    save_reload(actor);work.incarnation=actor.incarnation;
    level.Objects.rows.erase(7);level.registry.rows.erase(7);level.registry.rows[0].children.clear();
    frame(work.encode());assert(level.spawns==1); // Consumed after acknowledgement.
    work.scope=23;work.serial=2;frame(work.encode());assert(level.spawns==1);
}
