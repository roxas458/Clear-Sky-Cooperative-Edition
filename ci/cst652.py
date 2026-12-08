"""CST 0.65.2: host-authoritative scripted camera observation."""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
server=Path("src/server.cpp")
bridge=Path("src/bridge.cpp")
for name in ("cst_cutscene.hpp","cst_cutscene_bridge.inc","cst_cutscene_api.inc"):
    copyfile("ci/"+name,"src/"+name)
for name in ("cst_cutscene.hpp","cst_cutscene_capture.inc"):
    copyfile("ci/"+name,root/name)
copyfile("ci/cst_cutscene_test.cpp","tests/cst_cutscene_test.cpp")
edit(server,'#include "cst_campaign_boot.hpp"','#include "cst_campaign_boot.hpp"\n#include "cst_cutscene.hpp"')
edit(server,'    if(op=="FIRSTCHECKPOINT"){',
    '''    if(op=="CUTSCENE"||op=="CUTSCENEREAD"){
        // process() holds the world mutex; never persist or replay this state.
        static cst_cutscene::State cutscene;
        if(!id||!world.players.count(id))return "ERR cutscene_session";
        if(line.size()>cst_cutscene::wire_limit)return "ERR cutscene_arguments";
        if(op=="CUTSCENEREAD")
            {
            if(!end(in))return "ERR cutscene_arguments";
            auto view=cutscene.read(world.host);
            const auto h=world.players.find(world.host);
            const auto local=world.players.find(id);
            if(h==world.players.end()||local==world.players.end()||
               h->second.level!=view.scene.pose.map||local->second.level!=view.scene.pose.map)
                view.scene.pose={};
            return cst_cutscene::encode(view);
        }
        cst_cutscene::Sample sample;
        if(!cst_cutscene::parse_sample(in,sample))return "ERR cutscene_arguments";
        if(!sample.pose.map.empty()&&sample.pose.map!=world.players.at(id).level)sample.pose={};
        return cutscene.update(id,world.host,sample)?"OK CUTSCENE":"ERR cutscene_owner_or_revision";
    }
    if(op=="FIRSTCHECKPOINT"){''')
edit(bridge,'#include "cst_checkpoint.hpp"','#include "cst_checkpoint.hpp"\n#include "cst_cutscene.hpp"')
edit(bridge,'#include "cst_checkpoint_bridge.inc"','#include "cst_checkpoint_bridge.inc"\n#include "cst_cutscene_bridge.inc"')
edit(bridge,'void reset_travel(){travel.reset();checkpoint.reset();','void reset_travel(){travel.reset();checkpoint.reset();cst_scene.reset();')
edit(bridge,'                if(!transfer.advance(s.fd)){report("ERROR checkpoint transfer");return;}',
    '''                if(!transfer.advance(s.fd)){report("ERROR checkpoint transfer");return;}
                if(!cst_scene_exchange(s.fd)){report("ERROR cutscene state");return;}''')
edit(bridge,'#include "cst_checkpoint_api.inc"','#include "cst_checkpoint_api.inc"\n#include "cst_cutscene_api.inc"')
edit("src/bridge.h",'CST_API void cst_stop();',
    '''CST_API int cst_cutscene_submit(const char* fields);
CST_API int cst_cutscene_read(char* output,unsigned capacity);
CST_API void cst_stop();''')
# Observe only script-requested absolute camera animations, not ordinary
# bobbing, recoil, or player camera transforms.
script=root/"level_script.cpp"
edit(script,'float add_cam_effector2(LPCSTR fn, int id, bool cyclic, LPCSTR cb_func, float cam_fov)',
    '''void cst_camera_started(const char* name,int id,const void* effector);
float add_cam_effector2(LPCSTR fn, int id, bool cyclic, LPCSTR cb_func, float cam_fov)''')
edit(script,'''    Actor()->Cameras().AddCamEffector(e);
    return e->GetAnimatorLength();
}

void remove_cam_effector''',
    '''    Actor()->Cameras().AddCamEffector(e);
    cst_camera_started(fn,id,e);
    return e->GetAnimatorLength();
}

void remove_cam_effector''')
with script.open("a",encoding="utf-8") as f:
    f.write('\n#include "cst_cutscene_capture.inc"\n')
edit(hook,'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_cutscene.hpp"\ncst_cutscene::Sample cst_camera_sample();\nvoid cst_camera_reset();\nvoid cst_camera_follow_reset();\nvoid cst_camera_follow_update(bool guest,const cst_cutscene::View& view);')
edit(hook,'    bool watching_checkpoint=false;',
    '''    using SceneSubmit=int(*)(const char*);
    SceneSubmit scene_submit=nullptr;
    Status scene_read=nullptr;
    std::string scene_notice="Host camera: waiting";
    void scene_frame(){
        if(!scene_submit||!scene_read||!world_role||!world_role()){
            ::cst_camera_follow_update(false,{});
            scene_notice="Host camera: waiting";return;
        }
        const auto local=::cst_camera_sample();
        scene_submit(cst_cutscene::fields(local).c_str());
        char result[cst_cutscene::wire_limit+1]{};cst_cutscene::View view;
        if(scene_read(result,sizeof(result))<=0||!cst_cutscene::decode(result,view)||!view.host){
            ::cst_camera_follow_update(false,{});
            scene_notice="Host camera: waiting";
        }else{
            ::cst_camera_follow_update(world_role()==1,view);
            scene_notice=cst_cutscene::status(cst_cutscene::compare(view,local));
        }
    }
    bool watching_checkpoint=false;''')
edit(hook,'        if(watching_checkpoint)checkpoint_frame();',
    '        if(watching_checkpoint)checkpoint_frame();\n        scene_frame();')
edit(hook,'        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));',
    '''        checkpoint_status=reinterpret_cast<Status>(GetProcAddress(module,"cst_checkpoint_status"));
        scene_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,"cst_cutscene_submit"));
        scene_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_cutscene_read"));''')
edit(hook,'watching_checkpoint=false;checkpoint_history=nullptr;',
    '::cst_camera_follow_reset();::cst_camera_reset();scene_submit=nullptr;scene_read=nullptr;scene_notice="Host camera: waiting";watching_checkpoint=false;checkpoint_history=nullptr;')
edit(hook,'            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");',
    '            row(c.connected?"Last gameplay campaign report:":"Campaign unavailable");\n            row(scene_notice.c_str());')
# Apply the optional view after the native camera stack, but never when a
# native absolute camera is present (including its deferred queue).
camera=root/"ActorEffector.cpp"
edit(camera,'void CActorCameraManager::UpdateCamEffectors()\n{',
    '''void cst_camera_follow_apply(SCamEffectorInfo& info,const CActorCameraManager* manager,bool local_absolute);
void CActorCameraManager::UpdateCamEffectors()
{''')
edit(camera,'    inherited::UpdateCamEffectors();\n\n    m_cam_info_hud.d.normalize();',
    '''    inherited::UpdateCamEffectors();
    bool local_absolute=false;
    for(auto* e:m_EffectorsCam)if(e->AbsolutePositioning()){local_absolute=true;break;}
    for(auto* e:m_EffectorsCam_added_deffered)if(e->AbsolutePositioning()){local_absolute=true;break;}
    cst_camera_follow_apply(m_cam_info,this,local_absolute);

    m_cam_info_hud.d.normalize();''')
console=root/"console_commands.cpp"
edit(console,'void cst_first_save_intent(const char* name);',
    '''void cst_camera_follow_command(const char* args);
class CCC_CST_CameraFollow final : public IConsole_Command {
public:
    explicit CCC_CST_CameraFollow(pcstr name):IConsole_Command(name){bEmptyArgsHandled=true;bLowerCaseArgs=false;}
    void Execute(pcstr args) override {cst_camera_follow_command(args);}
};
void cst_first_save_intent(const char* name);''')
edit(console,'    CMD1(CCC_CST_Filesystem,"cst_fs_lab");',
    '''    CMD1(CCC_CST_Filesystem,"cst_fs_lab");
    CMD1(CCC_CST_CameraFollow,"cst_camera_follow");''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_cutscene_test tests/cst_cutscene_test.cpp)\nadd_test(NAME cutscene_state COMMAND cst_cutscene_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.1"','version="0.65.2"')
edit("src/cst_coop_menu.cpp","0.65.1","0.65.2",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.1",','row("CLEAR SKY TOGETHER 0.65.2",')
edit(hook,"[CST 0.65.1] frame hook active:","[CST 0.65.2] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.1","0.65.2")
old=Path("ci-runtime/CST_0.65.1_README.txt")
new=old.with_name("CST_0.65.2_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.1 - Shared Game Start","0.65.2 - Cutscene Synchronization",1)+"""

Cutscene Synchronization: native absolute scripted camera events are observed.
Connected guests may opt into sampled same-map viewpoint preview with
cst_camera_follow on/off. No synchronized animation, input lock, callback
replay or synchronized introduction yet.
See CUTSCENE_SYNC_0652.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.1","0.65.2",1)+
    "\n0.65.2: наблюдение за скриптовой камерой хоста и статус сцены у подключённых участников.\n",encoding="utf-8")
copyfile("ci/CUTSCENE_SYNC_0652.md","ci-runtime/CUTSCENE_SYNC_0652.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.2 Cutscene Synchronization foundation applied")
