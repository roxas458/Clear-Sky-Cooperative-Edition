// Exercise the generated movement-manager lease against a two-cell graph.
// The fixture exposes only the engine calls used by csce_npc_follow.inc.
#include <cstdint>
#include <cstdio>
#include "../upstream/src/xrGame/csce_level_path_retry.hpp"
#include "../upstream/src/xrGame/csce_ai_authority.hpp"
#include "../upstream/src/xrGame/csce_npc_rest_animation.hpp"
using u32=std::uint32_t;
using u64=std::uint64_t;
#include "../upstream/src/xrGame/movement_manager_space.h"
using namespace MovementManager;

struct Fvector { float x=0,y=0,z=0; };
struct Graph {
    bool loaded=true;
    const Graph* get_level_graph() const { return loaded?this:nullptr; }
    const Graph& level_graph() const { return *this; }
    bool valid_vertex_id(u32 vertex) const { return vertex==1||vertex==2; }
    bool inside(u32 vertex,Fvector p) const { return valid_vertex_id(vertex)&&p.x>=vertex&&p.x<vertex+1; }
    Fvector vertex_position(u32 vertex) const { return {float(vertex),0,0}; }
} graph;
Graph& ai(){return graph;}
struct { u32 dwTimeGlobal=100; } Device;
void Msg(const char*,...) {}

struct CMovementManager {
    struct Actor {
        bool safe=true;
        const Actor& ai_location() const { return *this; }
        u32 level_vertex_id() const { return 1; }
        Fvector Position() const { return {1.5f,0,0}; }
        bool cst_can_follow() const { return safe; }
        void cst_clear_idle() {}
        u32 ID() const { return 14401; }
    } actor;
    struct Restriction {
        bool point_allowed=true;
        bool accessible(u32 v) const { return graph.valid_vertex_id(v); }
        bool accessible(Fvector p) const { return point_allowed&&p.x>=1; }
    } restriction;
    struct Path {
        u32 vertex=1,changes=0;
        bool actual() const { return true; }
        void set_dest_vertex(u32 v){vertex=v;++changes;}
    } path;
    struct Detail {
        Fvector goal{1.25f,0,0};
        Fvector dest_position() const {return goal;}
        void set_dest_position(Fvector p){goal=p;}
    } local_detail;
    EPathType m_path_type=ePathTypeNoPath,m_cst_local_path=ePathTypeNoPath;
    bool distributed=false,m_cst_exact=false,m_cst_saved_detail=false,m_path_actuality=true;
    u32 m_cst_vertex=u32(-1),m_cst_local_vertex=u32(-1),m_cst_until=0;
    u32 m_cst_pending_vertex=u32(-1),m_cst_pending_until=0;
    u64 m_cst_epoch=0,m_cst_pending_epoch=0;
    Fvector m_cst_pending_goal{};
    Fvector m_cst_goal{},m_cst_local_detail{};
    bool enabled() const {return true;}
    const Actor& object() const {return actor;}
    Actor& object(){return actor;}
    bool wait_for_distributed_computation() const {return distributed;}
    const Restriction& restrictions() const {return restriction;}
    u32 level_dest_vertex_id() const {return path.vertex;}
    Path& level_path(){return path;}
    Detail& detail(){return local_detail;}
    void set_path_type(EPathType type){m_path_type=type;}
    bool cst_follow(u32 vertex,const Fvector* exact=nullptr);
    void cst_cancel_follow();
    void cst_expire_follow();
    bool cst_follow_active() const;
    const Fvector* cst_exact_goal() const;
};
#include "../upstream/src/xrGame/csce_npc_follow.inc"

#define CHECK(expr) do { if(!(expr)){std::fprintf(stderr,"route check failed on line %d\n",__LINE__);return 1;} } while(false)
int main(){
    using csce_rest_animation::rest_motion_ready;
    CHECK(rest_motion_ready(true,true,true,0.f));
    CHECK(!rest_motion_ready(true,false,true,0.f));
    CHECK(rest_motion_ready(true,false,true,0.f,true));
    CHECK(!rest_motion_ready(false,false,true,0.f,true));
    CHECK(!rest_motion_ready(true,false,false,0.f,true));
    CHECK(!rest_motion_ready(true,false,true,.2f,true));
    CHECK(!rest_motion_ready(true,false,true,0.f,false));
    CHECK(!rest_motion_ready(true,false,true,-1.f,true));
    CHECK(rest_motion_ready(true,false,true,.12f,true,true));
    CHECK(!rest_motion_ready(true,false,true,.12f,true,false));
    CHECK(!rest_motion_ready(true,true,true,.12f,false,true));
    CHECK(!rest_motion_ready(false,false,true,.12f,true,true));
    CHECK(!rest_motion_ready(true,false,false,.12f,true,true));
    CHECK(!rest_motion_ready(true,false,true,.15f,true,true));
    using csce_rest_animation::retain_interrupted_grant;
    CHECK(retain_interrupted_grant(true,true,true,false,false));
    CHECK(!retain_interrupted_grant(false,true,true,false,false));
    CHECK(!retain_interrupted_grant(true,false,true,false,false));
    CHECK(!retain_interrupted_grant(true,true,false,false,false));
    CHECK(!retain_interrupted_grant(true,true,true,true,false));
    CHECK(!retain_interrupted_grant(true,true,true,false,true));
    using csce_rest_animation::correction;
    CHECK(correction(.5f,510,false,false)==0.f);
    CHECK(correction(.99f,5,false,false)==0.f);
    CHECK(correction(.5f,510,false,true)>0.f);
    CHECK(correction(.8f,200,true,false)==0.f);
    CHECK(correction(.2f,210,true,false)>0.f);
    CHECK(correction(.95f,50,false,false)>.079f);
    const Fvector target{2.75f,0,0},moved{2.5f,0,0};
    for(auto original:{ePathTypeNoPath,ePathTypePatrolPath,ePathTypeGamePath,ePathTypeLevelPath}){
        CMovementManager move;
        move.m_path_type=original;
        CHECK(move.cst_follow(2,&target)&&move.cst_follow_active());
        CHECK(csce_ai_authority::planner_owned(true,move.cst_follow_active(),false));
        CHECK(move.m_path_type==ePathTypeLevelPath&&move.path.vertex==2);
        CHECK(move.cst_exact_goal()->x==target.x);
        CHECK(move.cst_follow(2,&moved)&&move.cst_exact_goal()->x==moved.x);
        CHECK(move.path.changes==1);
        csce_ai_authority::revoke();
        CHECK(!move.cst_exact_goal());
        CHECK(!csce_ai_authority::planner_owned(true,move.cst_follow_active(),false));
        move.cst_expire_follow();
        CHECK(move.m_path_type==original&&move.path.vertex==1&&move.detail().goal.x==1.25f);
    }
    CstLevelPathRetry retry;
    bool pending=false;
    unsigned submitted=0;
    const auto queue=[&](u32 now){
        retry.enqueue(now,2000,pending,[&]{++submitted;});
    };
    queue(0);queue(1);
    CHECK(submitted==1&&pending);
    pending=false;retry.failed(0);
    queue(1999);CHECK(!pending&&submitted==1);
    queue(2000);CHECK(pending&&submitted==2);
    pending=false;retry.failed(0xfffffff0u);
    queue(1000);CHECK(!pending&&submitted==2);
    queue(1984);CHECK(pending&&submitted==3);
    pending=false;retry.failed(10);retry.clear();queue(11);
    CHECK(pending&&submitted==4);

    CMovementManager async;
    async.distributed=true;
    const auto received=Device.dwTimeGlobal;
    CHECK(!async.cst_follow(2,&target)&&!async.cst_exact_goal());
    csce_ai_authority::revoke();
    CHECK(!async.cst_follow(2,&moved));
    async.cst_expire_follow();
    CHECK(async.path.changes==0);
    async.distributed=false;
    Device.dwTimeGlobal+=25;
    async.cst_expire_follow();
    CHECK(async.cst_exact_goal()&&async.cst_exact_goal()->x==moved.x);
    CHECK(async.m_cst_until==received+csce_ai_authority::route_lease_ms);
    async.distributed=true;
    csce_ai_authority::revoke();
    CHECK(async.cst_follow(2,&moved)&&async.path.changes==1);
    // Fresh sub-threshold jitter renews the checked in-flight goal
    // without replacing it while the native builder owns the path.
    csce_ai_authority::revoke();
    const Fvector jitter{2.54f,0,0};
    CHECK(async.cst_follow(2,&jitter)&&async.cst_exact_goal());
    CHECK(async.cst_exact_goal()->x==moved.x&&async.path.changes==1);
    CHECK(async.m_cst_pending_vertex==u32(-1));
    const auto old_deadline=async.m_cst_until;
    CHECK(!async.cst_follow(2,&target)&&async.cst_exact_goal());
    CHECK(async.cst_exact_goal()->x==moved.x);
    CHECK(async.m_cst_until==old_deadline);
    CHECK(async.m_cst_pending_vertex==2&&async.m_cst_pending_goal.x==target.x);
    csce_ai_authority::revoke(); // no fresh authority when the worker completes
    async.cst_expire_follow();
    CHECK(async.path.vertex==2);
    async.distributed=false;async.cst_expire_follow();
    CHECK(!async.cst_exact_goal()&&async.path.vertex==1);
    async.distributed=true;CHECK(!async.cst_follow(2,&target));
    async.cst_cancel_follow();async.distributed=false;async.cst_expire_follow();
    CHECK(!async.cst_exact_goal()&&async.path.vertex==1);
    async.distributed=true;CHECK(!async.cst_follow(2,&target));
    async.distributed=false;async.actor.safe=false;async.cst_expire_follow();
    CHECK(!async.cst_exact_goal()&&async.path.vertex==1);
    async.actor.safe=true;async.distributed=true;CHECK(!async.cst_follow(2,&target));
    Device.dwTimeGlobal+=csce_ai_authority::route_lease_ms;
    async.distributed=false;async.cst_expire_follow();
    CHECK(!async.cst_exact_goal()&&async.path.vertex==1);
    CMovementManager grace;
    CHECK(grace.cst_follow(2,&moved));
    grace.distributed=true;
    csce_ai_authority::revoke();
    const auto grace_until=grace.m_cst_until;
    CHECK(!grace.cst_follow(2,&target)&&grace.cst_exact_goal());
    CHECK(grace.m_cst_until==grace_until);
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==target.x);
    grace.distributed=true;
    csce_ai_authority::revoke();
    const Fvector far_goal{2.1f,0,0};
    CHECK(!grace.cst_follow(2,&far_goal)&&!grace.cst_exact_goal());
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==far_goal.x);
    grace.distributed=true;
    csce_ai_authority::revoke();
    const Fvector other_cell{1.8f,0,0};
    CHECK(!grace.cst_follow(1,&other_cell)&&!grace.cst_exact_goal());
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==other_cell.x);
    grace.cst_cancel_follow();
    CHECK(!grace.cst_exact_goal());
    CMovementManager missing;
    missing.m_path_type=ePathTypeLevelPath;
    missing.path.vertex=u32(-1);
    CHECK(missing.cst_follow(2,&target));
    missing.detail().set_dest_position(target);
    missing.cst_cancel_follow();
    CHECK(missing.path.vertex==1&&missing.detail().goal.x==missing.actor.Position().x);
    CMovementManager move;
    CHECK(!move.cst_follow(2)); // vertex-only users keep their native path-type guard
    CHECK(!move.cst_follow(1,&target));
    move.distributed=true;
    CHECK(!move.cst_follow(2,&target));
    move.distributed=false;
    move.actor.safe=false;
    CHECK(!move.cst_follow(2,&target));
    move.actor.safe=true;
    move.m_path_type=ePathTypeDummy;
    CHECK(!move.cst_follow(2,&target));
    move.m_path_type=ePathTypePatrolPath;
    CHECK(move.cst_follow(2,&target));
    move.restriction.point_allowed=false;
    CHECK(!move.cst_exact_goal());
    move.cst_expire_follow();
    CHECK(move.m_path_type==ePathTypePatrolPath);
    move.restriction.point_allowed=true;
    CHECK(move.cst_follow(2,&target));
    Device.dwTimeGlobal+=csce_ai_authority::route_lease_ms;
    move.cst_expire_follow();
    CHECK(!move.cst_exact_goal()&&move.path.vertex==1);
    CHECK(move.cst_follow(2,&target));
    move.set_path_type(ePathTypeGamePath); // a new native owner took the path
    move.cst_cancel_follow();
    CHECK(move.m_path_type==ePathTypeGamePath&&!move.cst_exact_goal());
}
