"""CST 0.16.6: player presence metadata, local body blocking and native HUD info."""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f"{path}: expected one anchor {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new,1),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
remote=Path("src/remote_players.hpp")
copyfile("ci/cst_player_presence.hpp",root/"cst_player_presence.hpp")
copyfile("ci/cst_player_presence.hpp","src/cst_player_presence.hpp")

# Presence extends the protocol without changing the existing legacy ABI or
# STATE / STATE2 responses. Only the new engine hook requests presence.
edit(remote,"unsigned motion=0, outfit=0; };","unsigned motion=0, outfit=0; std::string faction=\"-\"; unsigned alive=1; };")
edit(remote,'''        if(!in.eof()) { if(!(in>>p.yaw>>p.motion>>p.outfit)||(in>>word)||!valid_pose(p.yaw,p.motion,p.outfit)) return false; }''',
    '''        if(!in.eof()) {
            if(!(in>>p.yaw>>p.motion>>p.outfit)||!valid_pose(p.yaw,p.motion,p.outfit))return false;
            in>>std::ws;
            if(!in.eof()&&(!(in>>p.faction>>p.alive)||!token(p.faction)||p.alive>1||(in>>word)))return false;
        }''')
edit(server,"unsigned motion=0,outfit=0; };","unsigned motion=0,outfit=0; std::string faction=\"-\"; unsigned alive=1; };")
edit(server,"std::string state_line(bool detailed)","std::string state_line(bool detailed,bool presence=false)")
edit(server,"if(detailed) out<<' '<<p.yaw<<' '<<p.motion<<' '<<p.outfit; }",
    "if(detailed) out<<' '<<p.yaw<<' '<<p.motion<<' '<<p.outfit; if(presence)out<<' '<<p.faction<<' '<<p.alive; }")
edit(server,'''    const bool combined=op=="POSSTATE"||op=="POSESTATE";
    if(combined)op=op=="POSESTATE"?"POSE":"POS";''',
    '''    const bool presence=op=="POSEPROFILE";
    const bool combined=op=="POSSTATE"||op=="POSESTATE"||presence;
    if(combined)op=op=="POSSTATE"?"POS":"POSE";''')
edit(server,'''        if(!end(in)) return "ERR invalid_position";''',
    '''        std::string faction="-";unsigned alive=1;
        if(presence&&(!(in>>faction>>alive)||!cst::token(faction)||alive>1))return "ERR invalid_profile";
        if(!end(in)) return "ERR invalid_position";''')
edit(server,'''p.outfit=outfit; if(combined)return state_line(true);''',
    '''p.outfit=outfit;p.faction=faction;p.alive=alive; if(combined)return state_line(true,presence);''')
edit(server,'''    if((op=="STATE" || op=="STATE2") && end(in)) return state_line(op=="STATE2");''',
    '''    if((op=="STATE" || op=="STATE2" || op=="STATE3") && end(in)) return state_line(op!="STATE",op=="STATE3");''')
edit(bridge,'''            if(p.rfind("POSE ",0)==0)motion="POSESTATE"+p.substr(4);''',
    '''            if(p.rfind("POSEPROFILE ",0)==0)motion=p;
            else if(p.rfind("POSE ",0)==0)motion="POSESTATE"+p.substr(4);''')
edit("src/bridge.h",'''struct CstRemotePose { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49]; };''',
    '''struct CstRemotePose { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49]; };
struct CstPresence { uint32_t id; float x,y,z,yaw; uint32_t motion,outfit; char name[49],faction[49]; uint32_t alive; };''')
edit("src/bridge.h",'''CST_API int cst_clear_pose();''',
    '''CST_API int cst_pose_profile(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,const char* faction,unsigned alive);
CST_API int cst_remote_presence(const char* level,CstPresence* output,unsigned capacity);
CST_API int cst_clear_pose();''')
with bridge.open("a",encoding="utf-8") as f:
    f.write(r'''
int cst_pose_profile(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,const char* faction,unsigned alive){
    try{
        if(stop||!level||!token(level)||!faction||!cst::token(faction)||alive>1||!cst::coord(x)||!cst::coord(y)||!cst::coord(z)||!cst::valid_pose(yaw,motion,outfit))return 0;
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<"POSEPROFILE "<<level<<' '<<x<<' '<<y<<' '<<z<<' '<<yaw<<' '<<motion<<' '<<outfit<<' '<<faction<<' '<<alive;
        std::lock_guard<std::mutex> l(data);if(stop)return 0;pending=s.str();return 1;
    }catch(...){return 0;}
}
int cst_remote_presence(const char* level,CstPresence* output,unsigned capacity){
    static_assert(sizeof(CstPresence)==132,"CST presence ABI mismatch");
    try{
        if(!level||!token(level)||(!output&&capacity))return -1;
        std::lock_guard<std::mutex> l(data);auto visible=players.visible(level,now_seconds());
        unsigned n=static_cast<unsigned>(std::min<size_t>(capacity,visible.size()));
        for(unsigned i=0;i<n;++i){
            const auto& p=visible[i];auto& o=output[i];o={};
            o.id=p.id;o.x=p.x;o.y=p.y;o.z=p.z;o.yaw=p.yaw;o.motion=p.motion;o.outfit=p.outfit;o.alive=p.alive;
            std::memcpy(o.name,p.name.c_str(),p.name.size()+1);
            std::memcpy(o.faction,p.faction.c_str(),p.faction.size()+1);
        }
        return static_cast<int>(n);
    }catch(...){return -1;}
}
''')

edit(hook,'#include "cst_actor_profile.hpp"','#include "cst_actor_profile.hpp"\n#include "cst_player_presence.hpp"\n#include "character_info.h"')
edit(hook,"using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned);",
    "using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned);")
edit(hook,"char name[49]; };","char name[49],faction[49]; std::uint32_t alive; };")
edit(hook,'static_assert(sizeof(Remote)==80,"CST ABI mismatch");','static_assert(sizeof(Remote)==132,"CST presence ABI mismatch");')
edit(hook,'GetProcAddress(module,"cst_pose")','GetProcAddress(module,"cst_pose_profile")')
edit(hook,'GetProcAddress(module,"cst_remote_poses")','GetProcAddress(module,"cst_remote_presence")')
edit(hook,'''            tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit);''',
    '''            const auto faction=actor->CharacterInfo().Community().id();
            const auto* key=faction.c_str();
            tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit,key&&*key?key:"-",actor->g_Alive()?1u:0u);''')
# Replace the unconditional overhead diagnostic tags with native HUD target
# rendering. Reuse the same currently rendered proxy locations for collision.
s=hook.read_text(encoding="utf-8")
a=s.index("    void render_labels() {")
b=s.index("    std::map<unsigned,std::unique_ptr<Proxy>> proxies;",a)
s=s[:a]+'''    void render_labels() {} // native CHUDTarget renders focus-only info
    static cst_presence::Vec presence_vec(const Fvector& v){return {v.x,v.y,v.z};}
    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){
        if(!labels||!visuals||!tick||!world_role||!world_role()||proxies.empty()||Device.IsAnselActive)return false;
        if(player_map!=Level().name().c_str())return false;
        auto* actor=smart_cast<CActor*>(Level().CurrentEntity());
        if(!actor||!actor->g_Alive())return false;
        // The native HUD already traced world geometry and normal objects.
        float nearest=std::min(5.f,range-.015f);const Remote* chosen=nullptr;
        for(const auto& item:proxies){
            if(!item.second||!item.second->ready())continue;
            const auto& p=item.second->last;if(!p.alive)continue;
            float hit=0;
            if(cst_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit)){
                nearest=hit;chosen=&p;
            }
        }
        if(!chosen)return false;
        name=chosen->name;faction=chosen->faction;return true;
    }
    bool player_clip(CActor& actor,const Fvector& from,Fvector& to,Fvector& normal){
        if(!visuals||!tick||!world_role||!world_role()||proxies.empty()||!actor.g_Alive()||
            Level().CurrentControlEntity()!=&actor||player_map!=Level().name().c_str())return false;
        const float h=(actor.MovingState()&mcCrouch)?1.15f:1.75f;
        const Remote* obstacle=nullptr;float earliest=1.f;
        for(const auto& item:proxies){
            if(!item.second||!item.second->ready())continue;
            const auto& p=item.second->last;if(!p.alive)continue;
            float t=1.f;
            if(cst_presence::clip(presence_vec(from),presence_vec(to),{p.x,p.y,p.z},h,p.motion,.62f,t)&&t<earliest){
                earliest=t;obstacle=&p;
            }
        }
        if(!obstacle)return false;
        auto corrected=cst_presence::at(presence_vec(from),presence_vec(to),earliest);
        to.set(corrected.x,corrected.y,corrected.z);
        normal.set(to.x-obstacle->x,0.f,to.z-obstacle->z);
        if(normal.square_magnitude()>1e-6f)normal.normalize();else normal.set(0,0,0);
        return true;
    }
'''+s[b:]
hook.write_text(s,encoding="utf-8")
with (root/"Level.cpp").open("a",encoding="utf-8") as f:
    f.write('''
bool cst_player_clip(CActor& actor,const Fvector& from,Fvector& to,Fvector& normal){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    return cst_engine::hook.player_clip(actor,from,to,normal);
#else
    return false;
#endif
}
bool cst_player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    return cst_engine::hook.player_target(eye,dir,range,name,faction);
#else
    return false;
#endif
}
''')
actor=root/"Actor.cpp"
edit(actor,"void CActor::g_Physics(Fvector& _accel, float jump, float dt)",
    "bool cst_player_clip(CActor& actor,const Fvector& from,Fvector& to,Fvector& normal);\n\nvoid CActor::g_Physics(Fvector& _accel, float jump, float dt)")
edit(actor,'''            character_physics_support()->movement()->GetPosition(Position());
        }
        character_physics_support()->movement()->bSleep = false;''',
    '''            const Fvector before=Position();
            auto* control=character_physics_support()->movement();
            control->GetPosition(Position());
            Fvector normal;
            if(IsGameTypeSingle()&&control->IsCharacterEnabled()&&cst_player_clip(*this,before,Position(),normal)){
                control->SetPosition(Position());
                Fvector v;control->GetCharacterVelocity(v);
                const float inward=v.dotproduct(normal);
                if(inward<0.f)v.mad(normal,-inward);
                control->SetVelocity(v);
            }
        }
        character_physics_support()->movement()->bSleep = false;''')
hud=root/"HUDTarget.cpp"
edit(hud,"void CHUDTarget::Render()","bool cst_player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction);\n\nvoid CHUDTarget::Render()")
edit(hud,'''        if ((PP.RQ.O && PP.RQ.O->getVisible()) || is_poltergeist)''',
    '''        std::string player_name,player_faction;
        if(IsGameTypeSingle()&&cst_player_target(p1,dir,PP.RQ.range,player_name,player_faction)){
            C=C_ON_FRIEND;
            F->SetColor(subst_alpha(C,255));
            F->OutNext("%s",player_name.c_str());
            if(!player_faction.empty()&&player_faction!="-")
                F->OutNext("%s",StringTable().translate(player_faction.c_str()).c_str());
            fuzzyShowInfo=0.f;
        }
        else if ((PP.RQ.O && PP.RQ.O->getVisible()) || is_poltergeist)''')

# All historical tests remain. Version the generated files, not their sources.
for path in ("CMakeLists.txt",server,"src/cst_launcher.cpp","src/cst_gui.cpp",hook,*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire")
]):
    edit(path,"0.16.5","0.16.6")
edit("tests/checkpoint_test.py",'b"0.16.5"','b"0.16.6"')
p=Path("ci/pose_state_test.py")
Path("tests/pose_state_test.py").write_text(p.read_text(encoding="utf-8").replace("0.16.5","0.16.6"),encoding="utf-8")
copyfile("ci/player_presence_test.cpp","tests/player_presence_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_presence_test tests/player_presence_test.cpp)\nadd_test(NAME player_presence COMMAND cst_presence_test)\n")
old=Path("ci-runtime/CST_0.16.5_README.txt")
new=old.with_name("CST_0.16.6_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.16.5 - Smooth co-op","0.16.6 - Player interaction",1)+"""

Player interaction: living rendered peers now block ordinary local movement
with an experimental swept body check (not native network physics entities).
Existing overlapping spawns may move apart; teleports and dead peers do
not block. The correction uses the visible buffered pose, not raw future
positions. Test head-on walking/running, moving around a stationary peer,
different floor heights, reconnect and quickload; two real clients required.
HUD_INFO displays the peer name and actual actor community ID translated
by the normal HUD when the camera ray reaches a nearby visible peer (5m).
The old always-visible labels are removed. Unknown faction is not guessed.
The network metadata is self-reported, not an authenticated player identity.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.16.5","0.16.6")+
    "\n0.16.6: живые игроки препятствуют обычному движению друг друга. "
    "При наведении на видимого игрока в пределах 5 метров штатный HUD показывает позывной и настоящую группировку. "
    "Экспериментальная локальная проверка столкновения не является полной сетевой физикой.\n",encoding="utf-8")
print("CST 0.16.6 player interaction overlay applied")
