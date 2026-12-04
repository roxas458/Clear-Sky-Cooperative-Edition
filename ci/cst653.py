"""CST 0.65.3: read-only host dialogue synchronization."""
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
for name in ("cst_dialogue.hpp","cst_dialogue_bridge.inc","cst_dialogue_api.inc"):
    copyfile("ci/"+name,"src/"+name)
for name in ("cst_dialogue.hpp","cst_dialogue_capture.inc"):
    copyfile("ci/"+name,root/name)
copyfile("ci/cst_dialogue_test.cpp","tests/cst_dialogue_test.cpp")
edit(server,'#include "cst_cutscene.hpp"','#include "cst_cutscene.hpp"\n#include "cst_dialogue.hpp"')
edit(server,'    if(op=="CUTSCENE"||op=="CUTSCENEREAD"){',
    '''    if(op=="DIALOGUE"||op=="DIALOGUEREAD"){
        static cst_dialogue::State dialogue;
        if(!id||!world.players.count(id))return "ERR dialogue_session";
        if(line.size()>cst_dialogue::wire_limit)return "ERR dialogue_arguments";
        const auto host=world.players.find(world.host);
        if(op=="DIALOGUEREAD"){
            if(!end(in))return "ERR dialogue_arguments";
            if(host==world.players.end()||host->second.level!=world.players.at(id).level)
                return cst_dialogue::encode({});
            return cst_dialogue::encode(dialogue.read(world.host,host->second.level));
        }
        cst_dialogue::Sample sample;
        if(!cst_dialogue::parse(in,sample))return "ERR dialogue_arguments";
        if(sample.active&&sample.map!=world.players.at(id).level)return "ERR dialogue_map";
        return dialogue.update(id,world.host,sample)?"OK DIALOGUE":"ERR dialogue_owner_or_revision";
    }
    if(op=="CUTSCENE"||op=="CUTSCENEREAD"){''')
edit(bridge,'#include "cst_cutscene.hpp"','#include "cst_cutscene.hpp"\n#include "cst_dialogue.hpp"')
edit(bridge,'#include "cst_cutscene_bridge.inc"','#include "cst_cutscene_bridge.inc"\n#include "cst_dialogue_bridge.inc"')
edit(bridge,'checkpoint.reset();cst_scene.reset();','checkpoint.reset();cst_scene.reset();cst_dialogue_box.reset();')
edit(bridge,'                if(!cst_scene_exchange(s.fd)){report("ERROR cutscene state");return;}',
    '''                if(!cst_scene_exchange(s.fd)){report("ERROR cutscene state");return;}
                if(!cst_dialogue_exchange(s.fd)){report("ERROR dialogue state");return;}''')
edit(bridge,'#include "cst_cutscene_api.inc"','#include "cst_cutscene_api.inc"\n#include "cst_dialogue_api.inc"')
edit("src/bridge.h",'CST_API void cst_stop();',
    '''CST_API int cst_dialogue_submit(const char* fields);
CST_API int cst_dialogue_read(char* output,unsigned capacity);
CST_API void cst_stop();''')
# Observe already-displayed native lines and explicitly selected responses.
# The original dialog graph and all script actions remain untouched.
talk=root/"ui/UITalkWnd.cpp"
edit(talk,'#include "xrUICore/Buttons/UI3tButton.h"',
    '#include "xrUICore/Buttons/UI3tButton.h"\n#include "../cst_dialogue_capture.inc"')
edit(talk,'    UITalkDialogWnd->SetOthersName(m_pOthersInvOwner->Name());',
    '    UITalkDialogWnd->SetOthersName(m_pOthersInvOwner->Name());\n    cst_talk_begin(m_pOthersInvOwner->object_id());')
edit(talk,'    SayPhrase(phrase_id);\n    NeedUpdateQuestions();',
    '''    if(m_pCurrentDialog)
        cst_talk_choice(m_pCurrentDialog->GetDialogID().c_str(),phrase_id.c_str());
    SayPhrase(phrase_id);
    NeedUpdateQuestions();''')
edit(talk,'    UITalkDialogWnd->AddAnswer(SpeakerName, StringTable().translate(text).c_str(), i_am);',
    '''    UITalkDialogWnd->AddAnswer(SpeakerName, StringTable().translate(text).c_str(), i_am);
    cst_talk_line(i_am?1u:2u,m_pCurrentDialog?m_pCurrentDialog->GetDialogID().c_str():"-",text.c_str());''')
edit(talk,'        InventoryUtilities::SendInfoToLuaScripts("ui_talk_hide");',
    '        cst_talk_close();\n        InventoryUtilities::SendInfoToLuaScripts("ui_talk_hide");')
edit(talk,'            UITalkDialogWnd->Hide();\n            StopSnd();',
    '            UITalkDialogWnd->Hide();\n            cst_talk_close();\n            StopSnd();',2)
edit(hook,'#include "cst_cutscene.hpp"','#include "cst_cutscene.hpp"\n#include "cst_dialogue.hpp"\ncst_dialogue::Sample cst_talk_sample();\nvoid cst_talk_close();\nvoid cst_talk_display(const cst_dialogue::Sample& s);')
edit(hook,'    bool watching_checkpoint=false;',
    '''    SceneSubmit dialogue_submit=nullptr;
    Status dialogue_read=nullptr;
    unsigned dialogue_host=0;
    std::uint64_t dialogue_revision=0;
    std::string dialogue_notice="Dialogue: waiting";
    void dialogue_frame(){
        if(!dialogue_submit||!dialogue_read||!world_role||!world_role()){
            dialogue_notice="Dialogue: waiting";dialogue_host=0;dialogue_revision=0;return;
        }
        if(world_role()==2)dialogue_submit(cst_dialogue::fields(::cst_talk_sample()).c_str());
        else dialogue_submit(cst_dialogue::fields({}).c_str()); // enable guest mailbox
        char result[cst_dialogue::wire_limit+1]{};
        cst_dialogue::View view;
        if(dialogue_read(result,sizeof(result))<=0||!cst_dialogue::decode(result,view)||!view.host){
            dialogue_notice="Dialogue: waiting";return;
        }
        dialogue_notice=view.talk.active?(view.talk.speaker==2?"Dialogue: NPC speaking":view.talk.speaker==1?"Dialogue: host reply":"Dialogue: open"):"Dialogue: idle";
        if(dialogue_host!=view.host||dialogue_revision!=view.talk.revision){
            dialogue_host=view.host;dialogue_revision=view.talk.revision;
            if(world_role()==1)::cst_talk_display(view.talk);
        }
    }
    bool watching_checkpoint=false;''')
edit(hook,'        scene_frame();','        scene_frame();\n        dialogue_frame();')
edit(hook,'        scene_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_cutscene_read"));',
    '''        scene_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_cutscene_read"));
        dialogue_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,"cst_dialogue_submit"));
        dialogue_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_dialogue_read"));''')
edit(hook,'::cst_camera_follow_reset();::cst_camera_reset();',
    '::cst_talk_close();dialogue_submit=nullptr;dialogue_read=nullptr;dialogue_host=0;dialogue_revision=0;dialogue_notice="Dialogue: waiting";::cst_camera_follow_reset();::cst_camera_reset();')
edit(hook,'            row(scene_notice.c_str());','            row(scene_notice.c_str());\n            row(dialogue_notice.c_str());')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_dialogue_test tests/cst_dialogue_test.cpp)\nadd_test(NAME shared_dialogue COMMAND cst_dialogue_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.2"','version="0.65.3"')
edit("src/cst_coop_menu.cpp","0.65.2","0.65.3",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.2",','row("CLEAR SKY TOGETHER 0.65.3",')
edit(hook,"[CST 0.65.2] frame hook active:","[CST 0.65.3] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.2","0.65.3")
old=Path("ci-runtime/CST_0.65.2_README.txt")
new=old.with_name("CST_0.65.3_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.2 - Cutscene Synchronization","0.65.3 - Shared Dialogue",1)+"""

Shared Dialogue: joined same-map guests receive the latest native host
dialogue snapshot, including visible localization key and selected response ID.
No remote response execution, dialogue audio or quest mutation is introduced.
See SHARED_DIALOGUE_0653.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.2","0.65.3",1)+
    "\n0.65.3: состояние диалога хоста, последняя реплика и выбранный ответ у гостей.\n",encoding="utf-8")
copyfile("ci/SHARED_DIALOGUE_0653.md","ci-runtime/SHARED_DIALOGUE_0653.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.3 Shared Dialogue overlay applied")
