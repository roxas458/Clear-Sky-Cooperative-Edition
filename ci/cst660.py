"""CST 0.66.0: Campaign Stabilization validation candidate.

The corrected admission deadlines are in cst_pre_session.hpp, copied by
the existing native overlay. Keep the historical overlay order and make
the validation candidate identifiable in all binaries and release metadata.
"""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
# Correct convergence gaps in the final generated policy, without changing
# identity, native graph, lifecycle, script or player-clearance checks.
for folder in (Path("engine"), root):
    edit(folder/"cst_native_npc.hpp","d2>36.f && d2<=6400.f","d2>=.45f*.45f && d2<=6400.f")
edit(hook,"confirmed.stationary.count(match.host_id)&&cst_exp::idle_lease(here,host)",
    "confirmed.stationary.count(match.host_id)&&cst_npc_binding::position_aligned(here,host)&&cst_exp::idle_lease(here,host)")
edit(hook,'+" unmatched "+std::to_string(npc_unmatched)+" excluded "+std::to_string(npc_excluded);',
    '+" host unmatched "+std::to_string(npc_unmatched)+" guest-only keys "+std::to_string(npc_bindings.guest_only())+" excluded "+std::to_string(npc_excluded);')
# NPC appearance metadata is optional and backward readable. Keep byte
# encoding lossless for the engine's localized display names (not object IDs).
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    edit(detail,'    float speed=0;','    float speed=0;\n    std::string display_name={};')
    edit(detail,'inline bool valid(const Detail& d) {', '''inline bool display_name_ok(const std::string& value) {
    if(value.size()>96)return false;
    for(unsigned char c:value)if(c<32||c==127)return false;
    return true;
}
inline std::string display_name_hex(const std::string& value){
    constexpr char digits[]="0123456789abcdef";
    std::string out;out.reserve(value.size()*2);
    for(unsigned char c:value){out+=digits[c>>4];out+=digits[c&15];}
    return out;
}
inline bool display_name_decode(const std::string& hex,std::string& value){
    if(hex.empty()||hex.size()>192||hex.size()%2)return false;
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    std::string decoded;
    for(std::size_t i=0;i<hex.size();i+=2){
        const int hi=digit(hex[i]),lo=digit(hex[i+1]);
        if(hi<0||lo<0)return false;
        decoded+=static_cast<char>((hi<<4)|lo);
    }
    if(!display_name_ok(decoded))return false;
    value=std::move(decoded);return true;
}
inline bool valid(const Detail& d) {''')
    edit(detail,'return !d.present||(d.story', 'return display_name_ok(d.display_name)&&(d.display_name.empty()||(d.present&&d.extended))&&(!d.present||(d.story')
    edit(detail,'d.speed<=100)));','d.speed<=100))));')
    edit(detail,'        d.extended=true;\n    }\n    if(!valid(d)', '''        d.extended=true;
        in>>std::ws;
        if(!in.eof()){
            std::string field,hex;
            if(!(in>>field>>hex)||field!="N"||!display_name_decode(hex,d.display_name))return false;
        }
    }
    if(!valid(d)''')
    edit(detail,"<<d.flags<<' '<<d.speed;","<<d.flags<<' '<<d.speed;\n    if(d.present&&d.extended&&!d.display_name.empty())out<<\" N \"<<display_name_hex(d.display_name);")
    edit(detail,'a.speed==b.speed;','a.speed==b.speed&&a.display_name==b.display_name;')
# Apply only to the client inventory owner's own string, never mutate shared
# specific-character XML data or the object's native identity.
edit(root/"InventoryOwner.h",'    virtual LPCSTR Name() const;',
    '    virtual LPCSTR Name() const;\n    void cst_set_game_name(LPCSTR name){m_game_name=name;}')
edit(hook,'                if(owner->IsTalking())d.flags|=4;',
    '''                const char* name=owner->Name();
                if(name&&cst_detail::display_name_ok(name))d.display_name=name;
                if(owner->IsTalking())d.flags|=4;''')
edit(hook,'            // Confirmations distinguish host life transitions and reject gaps.',
    '''            if(host.kind=="npc"&&host.alive&&confirmed.name_confirmed.count(match.host_id)&&
               here.detail.display_name!=host.detail.display_name){
                if(auto* owner=smart_cast<CInventoryOwner*>(npc))
                    owner->cst_set_game_name(host.detail.display_name.c_str());
            }
            // Confirmations distinguish host life transitions and reject gaps.''')
edit(hook,'+" guest-only keys "+std::to_string(npc_bindings.guest_only())',
    '+" model mismatch "+std::to_string(npc_bindings.model_mismatch())+" guest-only keys "+std::to_string(npc_bindings.guest_only())')
edit("src/cst_server_browser.hpp",'version="0.65.5"','version="0.66.0"')
edit("src/cst_coop_menu.cpp","0.65.5","0.66.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.5",','row("CLEAR SKY TOGETHER 0.66.0",')
edit(hook,"[CST 0.65.5] frame hook active:","[CST 0.66.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.5","0.66.0")
old=Path("ci-runtime/CST_0.65.5_README.txt")
new=old.with_name("CST_0.66.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.5 - Join in Progress","0.66.0 - Campaign Stabilization",1)+"""

Campaign Stabilization validation candidate: bounded late-join reservation
deadlines, cancellation cleanup and regression coverage. Full native
compilation and multiplayer playtesting are separate release gates.
See CAMPAIGN_STABILIZATION_0660.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.5","0.66.0",1)+
    "\n0.66.0: стабилизация допуска в активную кампанию и проверка накопленных изменений.\n",encoding="utf-8")
# The current instructions override legacy instructions retained in historical overlays.
entry = """NATIVE ENTRY ONLY / ЕДИНСТВЕННЫЙ ЗАПУСК
Start bin/xrEngine.exe -> Cooperative. The public CST_LAUNCHER.exe is retired.
Keep bin/cst_launcher.exe and bin/cst_coop_menu.exe: they are internal services.
Do not start a separate local game in each profile.
No automated build without an explicit request; use manual CI only when approved.
Historical sections below are not current installation instructions.

"""
for doc in (new, p):
    doc.write_text(entry + doc.read_text(encoding="utf-8"), encoding="utf-8")
copyfile("ci/CAMPAIGN_STABILIZATION_0660.md","ci-runtime/CAMPAIGN_STABILIZATION_0660.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.66.0 Campaign Stabilization candidate overlay applied")
