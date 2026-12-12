// Included from UITalkWnd.cpp, using the same native translation service.
// Main game/UI thread only. No dialog graph, script, or sound is executed.
#include "csce_dialogue.hpp"
namespace {
csce_dialogue::Capture cst_talk_capture;
csce_dialogue::Choice cst_clicked_choice;
csce_dialogue::Clock::time_point cst_clicked_at{};
uint64_t cst_clicked_serial=0;
uint64_t cst_talk_incarnation=0;

// The engine can keep a dialog window alive across net_Destroy. Check the
// global first, then its incarnation, before touching any cached pointers.
bool cst_dialog_actor(CActor* actor){
    return actor&&actor==g_actor&&!actor->getDestroy()&&
        actor->cst_incarnation()==cst_talk_incarnation&&
        (!ClearSkyMode||(g_pGameLevel&&Level().cst_hud_world.ready()));
}
bool cst_dialog_pair(CActor* actor,CInventoryOwner* other){
    return cst_dialog_actor(actor)&&other&&actor->IsTalking()&&actor->GetTalkPartner()==other;
}
}
void cst_talk_begin(unsigned npc){
    cst_talk_capture.close();
    cst_talk_incarnation=g_actor?g_actor->cst_incarnation():0;
    if(ClearSkyMode&&cst_dialog_actor(g_actor)&&IsGameTypeSingle()&&g_actor->IsTalking())
        cst_talk_capture.begin(Level().name().c_str(),npc);
}
void cst_talk_line(unsigned speaker,const char* dialog,const char* text){
    if(dialog&&text)cst_talk_capture.line(speaker,dialog,text);
}
void cst_talk_choice(const char* dialog,const char* choice){
    if(dialog&&choice)cst_talk_capture.choose(dialog,choice);
}
void cst_talk_clicked(const char* key){
    if(!key||!g_pGameLevel||!IsGameTypeSingle()||!cst_dialog_actor(g_actor))return;
    const auto& sample=cst_talk_capture.sample();
    const std::string map=Level().name().c_str();
    if(!g_actor->IsTalking()&&(!sample.active||sample.map!=map))return;
    const auto encoded=csce_dialogue::choice_text_encode(key);
    if(encoded.empty()){
        Msg("[CSCE dialogue local] rejected caption: invalid or oversized");
        return;
    }
    csce_dialogue::Choice next{++cst_clicked_serial,map,encoded};
    if(!next.valid())return;
    cst_clicked_choice=std::move(next);cst_clicked_at=csce_dialogue::Clock::now();
    Msg("[CSCE dialogue local] serial=%llu key=%s",static_cast<unsigned long long>(cst_clicked_choice.serial),cst_clicked_choice.text.c_str());
}
csce_dialogue::Choice cst_talk_clicked_sample(){
    if(!g_pGameLevel||!IsGameTypeSingle()||!g_actor||cst_clicked_choice.map!=Level().name().c_str()||
       csce_dialogue::Clock::now()-cst_clicked_at>=csce_dialogue::choice_lease)return {};
    return cst_clicked_choice;
}
std::string cst_talk_choice_text(const std::string& key){
    std::string literal;
    if(csce_dialogue::choice_literal_decode(key,literal))return literal;
    return StringTable().translate(key.c_str()).c_str();
}
void cst_talk_choice_reset(){cst_clicked_choice={};cst_clicked_at={};}
void cst_talk_close(){cst_talk_capture.close();}
csce_dialogue::Sample cst_talk_sample(){
    if(!g_pGameLevel||!IsGameTypeSingle()||!cst_dialog_actor(g_actor)||!g_actor->IsTalking()||
        (cst_talk_capture.sample().active&&cst_talk_capture.sample().map!=Level().name().c_str()))
        cst_talk_close();
    return cst_talk_capture.sample();
}
void cst_talk_display(const csce_dialogue::Sample& s){
    if(!s.active)return;
    if(s.speaker&&s.phrase!="-"){
        const auto text=StringTable().translate(s.phrase.c_str());
        Msg("[CSCE dialogue] %s: %s",s.speaker==1?"Host":"NPC",text.c_str());
    }
    if(s.choice!="-")
        Msg("[CSCE dialogue] Host selected %s / %s",s.choice_dialog.c_str(),s.choice.c_str());
}
