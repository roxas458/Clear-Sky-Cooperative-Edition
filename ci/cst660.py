"""CST 0.76.4: Native Multiplayer Lobby.

The corrected admission deadlines are in cst_pre_session.hpp, copied by
the existing native overlay. Keep the historical overlay order and make
the validation candidate identifiable in all binaries and release metadata.
"""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    actual=s.count(old)
    if actual!=count:
        # Keep strict anchor checking, but report a bounded excerpt of the
        # actual generated source so the next fix need not guess its state.
        from difflib import SequenceMatcher
        lines=s.splitlines()
        needle=next((line.strip() for line in old.splitlines() if line.strip()),"")
        if needle and lines:
            ranked=sorted(((SequenceMatcher(None,needle,line.strip(),autojunk=False).ratio(),i)
                           for i,line in enumerate(lines) if line.strip()),reverse=True)
            for score,i in ranked[:2]:
                if score<0.35:continue
                print(f"[CST source anchor] {path}:{i+1} similarity={score:.2f}",flush=True)
                for n in range(max(0,i-2),min(len(lines),i+4)):
                    print(f"{n+1}: {lines[n][:350]}",flush=True)
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {actual}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
# Correct convergence gaps in the final generated policy, without changing
# identity, native graph, lifecycle, script or player-clearance checks.
# The current native NPC step policy already uses a bounded .45–6 m
# correction window. Validate the existing rule instead of applying an
# obsolete squared-distance anchor from a different helper.
for folder in (Path("engine"), root):
    policy=(folder/"cst_native_npc.hpp").read_text(encoding="utf-8")
    if policy.count("d<.45f||d>6.f||std::abs(dy)>.6f")!=1:
        raise RuntimeError("Unexpected native NPC correction policy: "+str(folder))
    # Route around the direct-step vertical limit via the existing checked
    # native graph path. Keep the 80 m range and 3 m vertical safety limit.
    edit(folder/"cst_native_npc.hpp",
        "return d2>2.25f && d2<=6400.f && std::abs(dy)<=3.f;",
        "return std::isfinite(d2) && d2<=6400.f && std::abs(dy)<=3.f && (d2>2.25f || std::abs(dy)>.6f);")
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
    edit(detail,'d.gait<=3)));','d.gait<=3))));')
    edit(detail,'''        d.extended=true;
        in>>std::ws;
        if(!in.eof()){
            std::string tag;
            if(!(in>>tag>>d.stance>>d.gait)||tag!="A")return false;
            d.locomotion=true;
        }
    }
    if(!valid(d)''', '''        d.extended=true;
        in>>std::ws;
        std::string field;
        if(!in.eof()){
            if(!(in>>field))return false;
            if(field=="A"){
                if(!(in>>d.stance>>d.gait))return false;
                d.locomotion=true;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
        }
        if(!field.empty()){
            std::string hex;
            if(field!="N"||!(in>>hex)||!display_name_decode(hex,d.display_name))return false;
        }
    }
    if(!valid(d)''')
    edit(detail,'if(d.present&&d.locomotion)out<<" A "<<d.stance<<\' \'<<d.gait;',
        'if(d.present&&d.locomotion)out<<" A "<<d.stance<<\' \'<<d.gait;\n    if(d.present&&d.extended&&!d.display_name.empty())out<<" N "<<display_name_hex(d.display_name);')
    edit(detail,'a.gait==b.gait;','a.gait==b.gait&&a.display_name==b.display_name;')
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
# Specific-character metadata, independent of the display name and native
# object identity. Use the existing native rank/reputation setters only for
# already confirmed profiles; never live-reload a character XML or visual.
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    edit(detail,'struct Detail {', '''struct Profile {
    bool present=false;
    std::string template_id="-",specific_id="-",icon="-",voice="-";
    int rank=0,reputation=0,community=-1;
};
inline bool same_profile(const Profile& a,const Profile& b){
    return a.present&&b.present&&a.template_id==b.template_id&&a.specific_id==b.specific_id&&
        a.icon==b.icon&&a.voice==b.voice&&a.community==b.community;
}
inline bool equal_profile(const Profile& a,const Profile& b){
    return a.present==b.present&&a.template_id==b.template_id&&a.specific_id==b.specific_id&&
        a.icon==b.icon&&a.voice==b.voice&&a.rank==b.rank&&a.reputation==b.reputation&&a.community==b.community;
}
struct Detail {''')
    edit(detail,'    std::string display_name={};','    std::string display_name={};\n    Profile profile={};')
    edit(detail,'inline bool valid(const Detail& d) {', '''inline bool profile_ok(const Profile& p){
    if(!p.present)return true;
    return token(p.template_id)&&p.template_id!="-"&&token(p.specific_id)&&p.specific_id!="-"&&
        !p.icon.empty()&&!p.voice.empty()&&display_name_ok(p.icon)&&display_name_ok(p.voice)&&
        p.rank>=0&&p.rank<=1000000&&p.reputation>=-1000000&&p.reputation<=1000000&&
        p.community>=0&&p.community<=255;
}
inline bool valid(const Detail& d) {''')
    edit(detail,'return display_name_ok(d.display_name)&&','return profile_ok(d.profile)&&(!d.profile.present||(d.present&&d.extended))&&display_name_ok(d.display_name)&&')
    edit(detail,'''        if(!field.empty()){
            std::string hex;
            if(field!="N"||!(in>>hex)||!display_name_decode(hex,d.display_name))return false;
        }''','''        if(!field.empty()){
            std::string hex;
            if(field=="N"){
                if(!(in>>hex)||!display_name_decode(hex,d.display_name))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(!field.empty()){
                auto& p=d.profile;std::string icon,voice;
                if(field!="P"||!(in>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                   !display_name_decode(icon,p.icon)||!display_name_decode(voice,p.voice))return false;
                p.present=true;
            }
        }''')
    edit(detail,'out<<" N "<<display_name_hex(d.display_name);','''out<<" N "<<display_name_hex(d.display_name);
    if(d.present&&d.extended&&d.profile.present){
        const auto& p=d.profile;
        out<<" P "<<p.template_id<<' '<<p.specific_id<<' '<<display_name_hex(p.icon)<<' '<<display_name_hex(p.voice)
           <<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;
    }''')
    edit(detail,'a.display_name==b.display_name;','a.display_name==b.display_name&&equal_profile(a.profile,b.profile);')
edit(root/"InventoryOwner.h",'    void cst_set_game_name(LPCSTR name){m_game_name=name;}',
    '''    void cst_set_game_name(LPCSTR name){m_game_name=name;}
    shared_str cst_specific_id() const {return CharacterInfo().m_SpecificCharacterId;}
    bool cst_apply_rank_reputation(int rank,int reputation);''')
with (root/"InventoryOwner.cpp").open("a",encoding="utf-8") as f:
    f.write('''
bool CInventoryOwner::cst_apply_rank_reputation(int rank,int reputation){
    if(!IsGameTypeSingle()||!ai().get_alife()||IsTalking()||IsTrading())return false;
    auto* entity=smart_cast<CEntityAlive*>(this);
    if(!entity||!entity->g_Alive())return false;
    auto* native=ai().alife().objects().object(entity->ID(),true);
    if(!native||!native->m_bOnline||!smart_cast<CSE_ALifeTraderAbstract*>(native)||
       !native->name_replace()||!entity->cName().c_str()||
       xr_strcmp(native->name_replace(),entity->cName().c_str()))return false;
    if(rank<0||rank>1000000||reputation<-1000000||reputation>1000000)return false;
    if(Rank()!=rank)SetRank(rank);
    if(Reputation()!=reputation)SetReputation(reputation);
    return Rank()==rank&&Reputation()==reputation;
}
''')
edit(hook,'                if(name&&cst_detail::display_name_ok(name))d.display_name=name;', '''                if(name&&cst_detail::display_name_ok(name))d.display_name=name;
                cst_detail::Profile profile;
                const auto templ=owner->CharacterInfo().Profile(),specific=owner->cst_specific_id();
                if(templ.size()&&specific.size()){
                    const char* icon=owner->IconName();
                    const char* voice=owner->SpecificCharacter().sound_voice_prefix();
                    profile.present=true;
                    profile.template_id=templ.c_str();profile.specific_id=specific.c_str();
                    profile.icon=icon&&*icon?icon:"-";profile.voice=voice&&*voice?voice:"-";
                    profile.rank=owner->Rank();profile.reputation=owner->Reputation();profile.community=owner->Community();
                    if(cst_detail::profile_ok(profile))d.profile=std::move(profile);
                }''')
edit(hook,'            // Confirmations distinguish host life transitions and reject gaps.',
    '''            if(host.kind=="npc"&&host.alive&&confirmed.profile_confirmed.count(match.host_id)&&
               cst_detail::same_profile(here.detail.profile,host.detail.profile)&&
               (here.detail.profile.rank!=host.detail.profile.rank||here.detail.profile.reputation!=host.detail.profile.reputation)){
                if(auto* owner=smart_cast<CInventoryOwner*>(npc))
                    owner->cst_apply_rank_reputation(host.detail.profile.rank,host.detail.profile.reputation);
            }
            // Confirmations distinguish host life transitions and reject gaps.''')
edit(hook,'+" model mismatch "+std::to_string(npc_bindings.model_mismatch())',
    '+" profile mismatch "+std::to_string(npc_bindings.profile_mismatch())+" model mismatch "+std::to_string(npc_bindings.model_mismatch())')
# Host profiles can be applied to an existing offline NPC before the native
# spawn packet, only in the opt-in guest entity-replication mode.
for folder in (Path("engine"),root):
    copyfile("ci/cst_spawn_profile.hpp",folder/"cst_spawn_profile.hpp")
copyfile("ci/cst_spawn_profile_native.inc",root.parent/"xrServerEntities/cst_spawn_profile_native.inc")
copyfile("ci/cst_spawn_profile_switch.inc",root/"cst_spawn_profile_switch.inc")
edit(hook,'#include "cst_npc_binding.hpp"','#include "cst_npc_binding.hpp"\n#include "cst_spawn_profile.hpp"')
edit(hook,'cst_ai_authority::revoke();npc_bindings.clear();',
    'if(unified_authority.clear())cst_zone::mailbox.reset();cst_spawn_profile::catalogue.clear();cst_ai_authority::revoke();npc_bindings.clear();',3)
edit(hook,'        if(!native_gate.accept(replica.owner,replica.revision,map))return;',
    '''        if(!native_gate.accept(replica.owner,replica.revision,map))return;
        const auto admission=unified_authority.accept(replica.owner,replica.revision,map);
        if(admission==cst_ai_authority::SessionAuthority::Acceptance::Rejected)return;
        if(admission==cst_ai_authority::SessionAuthority::Acceptance::Changed){
            npc_bindings.clear();cst_spawn_profile::catalogue.clear();
            cst_zone::mailbox.reset();reset_population();
            Msg("[CST A-Life authority] owner=%u map=%s live_revision=%llu",
                replica.owner,map,static_cast<unsigned long long>(replica.revision));
        }
        if(entity_replication&&cst_runtime::controller().managed()&&cst_profile_verified())
            cst_spawn_profile::catalogue.update(replica.owner,replica.revision,map,replica.records);
        else cst_spawn_profile::catalogue.clear();''')
edit(root.parent/"xrServerEntities/xrServer_Objects_ALife_Monsters.h",'class CALifeMonsterBrain;',
    'namespace cst_detail {struct Detail;}\nclass CALifeMonsterBrain;')
edit(root.parent/"xrServerEntities/xrServer_Objects_ALife_Monsters.h",'    void SetRank(CHARACTER_RANK_VALUE val);',
    '    void SetRank(CHARACTER_RANK_VALUE val);\n    bool cst_apply_spawn_profile(const cst_detail::Detail& d);')
with (root.parent/"xrServerEntities/xrServer_Objects_ALife_Monsters.cpp").open("a",encoding="utf-8") as f:
    f.write('\n#ifdef XRGAME_EXPORTS\n#include "cst_spawn_profile_native.inc"\n#endif\n')
switcher=root/"alife_switch_manager.cpp"
edit(switcher,'#include "Level.h"',
    '#include "Level.h"\n#include "xrServer_Objects_ALife_Monsters.h"\n#include "cst_spawn_profile.hpp"\n#include "cst_spawn_profile_switch.inc"')
edit(switcher,'    object->m_bOnline = true;\n\n    NET_Packet tNetPacket;',
    '''    // This is the original native offline-to-online transition, before
    // the engine creates a client-side model or animation state.
    const auto& g=ai().game_graph();
    if(g.valid_vertex_id(object->m_tGraphID)){
        const auto scope=g.header().level(g.vertex(object->m_tGraphID)->level_id()).name();
        if(scope.c_str())cst_before_native_online(object,objects(),scope.c_str());
    }
    object->m_bOnline = true;

    NET_Packet tNetPacket;''')
copyfile("ci/spawn_profile_test.cpp","tests/spawn_profile_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_spawn_profile_test tests/spawn_profile_test.cpp)\nadd_test(NAME spawn_profile_catalogue COMMAND cst_spawn_profile_test)\n")
# Compare full native registries, independently of render visibility.
for folder in (Path("engine"),root):
    copyfile("ci/cst_population.hpp",folder/"cst_population.hpp")
edit(hook,'#include "cst_spawn_profile.hpp"','#include "cst_spawn_profile.hpp"\n#include "cst_population.hpp"')
edit(hook,'    unsigned zone_corrected=0;',
    '''    unsigned zone_corrected=0;
    cst_population::Report population_report;
    cst_population::History population_history;
    std::chrono::steady_clock::time_point population_at{},population_log_at{};
    unsigned population_owner=0;
    std::string population_scope;
    void reset_population(){population_history.clear();population_report={};population_at={};population_log_at={};population_owner=0;population_scope.clear();}''')
edit(hook,'void reset_zone_view(){cst_zone::mailbox.reset();',
    'void reset_zone_view(){reset_population();cst_zone::mailbox.reset();')
edit(hook,'if(!snapshot.owner){zone_view={};zone_hud=" | Zone: waiting";return;}',
    'if(!snapshot.owner){reset_population();zone_view={};zone_hud=" | Zone: waiting";return;}')
edit(hook,'        zone_view=std::move(snapshot);',
    '''        if(role==1){
            if(population_owner!=snapshot.owner||population_scope!=map||
               snapshot.census.scope!=map||
               now-population_at>std::chrono::seconds(3))reset_population();
            if(!pending.first.empty()){
                cst_zone::Census local;std::string verb;
                std::istringstream input(pending.first);
                if(input>>verb&&verb=="ZONEPUT"&&cst_zone::read(input,local)&&local.scope==map){
                    population_report=population_history.update(local,snapshot,now);
                    if(population_report.ready&&(population_report.stable_missing||population_report.stable_extra||
                        population_report.stable_displaced)&&
                        (population_log_at==std::chrono::steady_clock::time_point{}||
                            now-population_log_at>=std::chrono::milliseconds(1500))){
                        population_log_at=now;
                        Msg("[CST NPC population] stable missing=%u extra=%u displaced=%u other_map_host=%u other_map_guest=%u",
                            population_report.stable_missing,population_report.stable_extra,population_report.stable_displaced,
                            population_report.host_here_guest_elsewhere,population_report.guest_here_host_elsewhere);
                    }
                    population_at=now;population_owner=snapshot.owner;population_scope=map;
                }else reset_population();
            }
            zone_hud+=cst_population::hud(population_report);
        }else reset_population();
        zone_view=std::move(snapshot);''')
# Refuse to treat inconsistent native squad links as a complete census.
zone=root/"cst_zone_engine.hpp"
edit(zone,'            r.members=(unsigned)group->squad_members().size();r.alive=r.members?1:0;',
    '''            r.members=(unsigned)group->squad_members().size();r.alive=r.members?1:0;
            for(const auto& member:group->squad_members()){
                auto* m=member.second;
                if(!m||registry.object(member.first,true)!=m||m->ID!=member.first||m->m_group_id!=group->ID)
                    complete=false;
            }''')
edit(zone,'            if(creature->m_group_id!=ALife::_OBJECT_ID(-1))\n                r.squad=cst_zone_name(registry.object(creature->m_group_id,true));',
    '''            if(creature->m_group_id!=ALife::_OBJECT_ID(-1)){
                auto* group_object=registry.object(creature->m_group_id,true);
                auto* parent_group=smart_cast<CSE_ALifeOnlineOfflineGroup*>(group_object);
                r.squad=cst_zone_name(group_object);
                if(!parent_group)complete=false;
                else{
                    const auto member=parent_group->squad_members().find(creature->ID);
                    if(member==parent_group->squad_members().end()||member->second!=creature)complete=false;
                }
            }''')
copyfile("ci/population_test.cpp","tests/population_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_population_test tests/population_test.cpp)\nadd_test(NAME shared_population COMMAND cst_population_test)\n")
# Extend the existing census with optional native offline human profiles.
# R stays readable; R2 is explicitly typed and must pass all metadata guards.
for folder in (Path("src"),Path("engine"),root):
    census=folder/"cst_zone_census.hpp"
    edit(census,'#include <algorithm>','#include "cst_npc_detail.hpp"\n#include <algorithm>')
    edit(census,'unsigned graph=0,team=0,online=0,alive=0,members=0,free_movement=0;',
        'unsigned graph=0,team=0,online=0,alive=0,members=0,free_movement=0;\n    cst_detail::Detail appearance={};\n    int native_community=-1;\n    unsigned native_task=0;')
    edit(census,'inline bool valid(const Row& r){','''inline bool human_appearance(const Row& r){
    const auto& d=r.appearance;
    return r.kind=="npc"&&!r.story&&!r.online&&r.alive&&r.site=="-"&&r.squad=="-"&&
        d.present&&d.extended&&!d.story&&!d.flags&&d.section==r.section&&d.name==r.name&&
        d.model!="-"&&d.profile.present&&!d.display_name.empty()&&cst_detail::valid(d);
}
inline bool valid(const Row& r){''')
    edit(census,'return (r.kind=="npc"||r.kind=="mutant"||r.kind=="squad")',
        'return (r.native_community>=-1&&r.native_community<=65535&&r.native_task<=2&&\n        ((r.native_community==-1&&!r.native_task)||r.kind=="npc")&&\n        (!r.native_task||(r.site!="-"&&r.site!="unknown"&&r.alive))&&\n        (!r.appearance.present||r.native_community==-1||r.native_community==r.appearance.profile.community))&&\n        (!r.appearance.present||human_appearance(r))&&(r.kind=="npc"||r.kind=="mutant"||r.kind=="squad")')
    edit(census,'''    for(const auto& r:c.rows)out<<" R "<<r.kind<<' '<<r.section<<' '<<r.name<<' '<<r.level<<' '<<r.site<<' '<<r.squad<<' '<<r.story<<' '<<r.graph<<' '<<r.team<<' '<<r.online<<' '<<r.alive<<' '<<r.members<<' '<<r.free_movement;''',
        '''    for(const auto& r:c.rows){
        const bool faction=r.native_community>=0||r.native_task;
        out<<(faction?(r.appearance.present?" R4 ":" R3 "):(r.appearance.present?" R2 ":" R "))<<r.kind<<' '<<r.section<<' '<<r.name<<' '<<r.level<<' '<<r.site<<' '<<r.squad<<' '<<r.story<<' '<<r.graph<<' '<<r.team<<' '<<r.online<<' '<<r.alive<<' '<<r.members<<' '<<r.free_movement;
        if(r.appearance.present){
            const auto& d=r.appearance;const auto& p=d.profile;
            out<<' '<<d.model<<' '<<d.squad<<' '<<d.subgroup<<' '<<cst_detail::display_name_hex(d.display_name)
               <<' '<<p.template_id<<' '<<p.specific_id<<' '<<cst_detail::display_name_hex(p.icon)<<' '<<cst_detail::display_name_hex(p.voice)
               <<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;
        }
        if(faction)out<<' '<<r.native_community<<' '<<r.native_task;
    }''')
    edit(census,'''||tag!="R")return false;
        c.rows.push_back(std::move(r));''','''||(tag!="R"&&tag!="R2"&&tag!="R3"&&tag!="R4"))return false;
        if(tag=="R2"||tag=="R4"){
            auto& d=r.appearance;auto& p=d.profile;
            std::string name,icon,voice;
            d.present=d.extended=p.present=true;d.section=r.section;d.name=r.name;
            if(!(in>>d.model>>d.squad>>d.subgroup>>name>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                !cst_detail::display_name_decode(name,d.display_name)||
                !cst_detail::display_name_decode(icon,p.icon)||
                !cst_detail::display_name_decode(voice,p.voice)||!human_appearance(r))return false;
        }
        if(tag=="R3"||tag=="R4"){
            if(!(in>>r.native_community>>r.native_task)||
                (r.native_community==-1&&!r.native_task))return false;
        }
        if(!valid(r))return false;
        c.rows.push_back(std::move(r));''')
# The capture path does not choose a new character or modify the host.
edit(zone,'#include "ai_space.h"','#include "ai_space.h"\n#include "specific_character.h"\n#include "cst_human_capture.inc"')
copyfile("ci/cst_human_capture.inc",root/"cst_human_capture.inc")
edit(zone,'            r.free_movement=cst_zone_free(creature)?1:0;',
    '''            r.free_movement=cst_zone_free(creature)?1:0;
            if(r.kind=="npc"){
                if(auto* human=smart_cast<CSE_ALifeHumanAbstract*>(creature)){
                    const int community=static_cast<int>(human->Community());
                    if(human->Community()!=NO_COMMUNITY_INDEX&&community>=0&&community<=65535)r.native_community=community;
                    if(r.alive&&r.site!="-"&&r.site!="unknown"&&
                       creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)){
                        auto* site=registry.object(creature->m_smart_terrain_id,true);
                        if(site&&smart_cast<CSE_ALifeSmartZone*>(site))
                            r.native_task=creature->m_task_reached?2u:1u;
                    }
                }
                if(r.level!=census.scope)cst_capture_human(creature,r);
            }''')
# Preserve native community/task observations in the server A catalogue.
edit("src/cst_unified_alife.hpp",'r.graph,r.online,r.alive,r.members,0,r.team,r.site,r.squad};',
    'r.graph,r.online,r.alive,r.members,0,r.team,r.site,r.squad,r.native_community,r.native_task};')
# The checkpoint archive already persists the complete census wire. Include
# the newly observed community/task in archive divergence detection as well.
edit("src/cst_world_archive.hpp",'if(x.name!=y.name||x.level!=y.level||x.graph!=y.graph||x.team!=y.team||x.alive!=y.alive||',
    '''if(x.name!=y.name||x.level!=y.level||x.graph!=y.graph||x.team!=y.team||x.alive!=y.alive||
               (x.native_community>=0&&y.native_community>=0&&x.native_community!=y.native_community)||
               (x.native_task&&y.native_task&&x.native_task!=y.native_task)||''')
# Factory authorization is narrow, opt-in and pre-registration.
edit(root/"alife_simulator_base.h",'LPCSTR cst_name = nullptr, unsigned cst_team = 255);',
    'LPCSTR cst_name = nullptr, unsigned cst_team = 255, const cst_detail::Detail* cst_human = nullptr);')
edit(root/"alife_simulator_base.h",'class CALifeSimulatorBase', 'namespace cst_detail {struct Detail;}\nclass CALifeSimulatorBase')
factory=root/"alife_simulator_base.cpp"
edit(factory,'#include "xrServer_Objects_ALife_Monsters.h"','#include "xrServer_Objects_ALife_Monsters.h"\n#include "cst_npc_detail.hpp"')
edit(factory,'LPCSTR cst_name, unsigned cst_team)\n{','LPCSTR cst_name, unsigned cst_team, const cst_detail::Detail* cst_human)\n{')
edit(factory,'    if(cst_name){\n        auto* m=smart_cast<CSE_ALifeMonsterAbstract*>(abstract);',
    '''    CSE_ALifeHumanStalker* cst_new_human=nullptr;
    if(cst_human){
        cst_new_human=smart_cast<CSE_ALifeHumanStalker*>(abstract);
        if(!cst_name||!registration||parent_id!=u16(-1)||!cst_new_human||
           cst_human->name!=cst_name||cst_human->section!=section||
           !cst_new_human->cst_prepare_human_replica(*cst_human,cst_team)){
            F_entity_Destroy(abstract);return nullptr;
        }
    }else if(cst_name){
        auto* m=smart_cast<CSE_ALifeMonsterAbstract*>(abstract);''')
edit(factory,'    dynamic_object->spawn_supplies();\n    dynamic_object->on_spawn();',
    '''    dynamic_object->spawn_supplies();
    if(cst_new_human)cst_new_human->cst_replica_profile=nullptr;
    dynamic_object->on_spawn();''')
trader=root.parent/"xrServerEntities/xrServer_Objects_ALife_Monsters.h"
edit(trader,'    bool cst_apply_spawn_profile(const cst_detail::Detail& d);',
    '''    bool cst_apply_spawn_profile(const cst_detail::Detail& d);
    bool cst_prepare_human_replica(const cst_detail::Detail& d,unsigned team);
    const cst_detail::Detail* cst_replica_profile=nullptr;''')
native=root.parent/"xrServerEntities/xrServer_Objects_ALife_Monsters.cpp"
edit(native,'#include "specific_character.h"','#include "specific_character.h"\n#ifdef XRGAME_EXPORTS\n#include "../xrGame/cst_npc_detail.hpp"\n#endif')
edit(native,'''    if (m_SpecificCharacter.size())
        return m_SpecificCharacter;

    CCharacterInfo char_info;''','''    if (m_SpecificCharacter.size())
        return m_SpecificCharacter;
#ifdef XRGAME_EXPORTS
    if(cst_replica_profile){
        const auto& d=*cst_replica_profile;
        set_specific_character(d.profile.specific_id.c_str());
        m_character_name=d.display_name.c_str();
        m_rank=d.profile.rank;m_reputation=d.profile.reputation;
        return m_SpecificCharacter;
    }
#endif

    CCharacterInfo char_info;''')
edit(root/"alife_trader_abstract.cpp",'''    m_SpecificCharacter = shared_str();
    m_community_index = NO_COMMUNITY_INDEX;''','''    // Replicas were initialized by the native registration path. Do not
    // randomly choose a second profile while generating the PDA/supplies.
    if(!cst_replica_profile){
        m_SpecificCharacter = shared_str();
        m_community_index = NO_COMMUNITY_INDEX;
    }''')
# Feed only complete, consecutive, unique human rows to the same bounded
# creation scheduler. Humans are never eligible for automatic withdrawal.
for folder in (Path("engine"),root):
    entity=folder/"cst_entity_replication.hpp"
    edit(entity,'''    if(!cst_zone::valid(r)||!r.free_movement||r.kind!="mutant"||
       r.level==scope||r.name=="unknown"||r.team==255)return false;''','''    if(!cst_zone::valid(r)||r.level==scope||r.name=="unknown"||r.team==255)return false;
    if(r.kind=="npc"){
        if(!cst_zone::human_appearance(r))return false;
    }else if(r.kind!="mutant"||!r.free_movement)return false;''')
    edit(entity,'''a.graph==b.graph&&a.level==b.level&&a.team==b.team;''',
        '''a.graph==b.graph&&a.level==b.level&&a.team==b.team&&
        (a.kind!="npc"||cst_detail::equal(a.appearance,b.appearance));''')
    # The tracker now separates human retirement requests from physical
    # withdrawal decisions. Do not exclude human ledger entries here.
edit(root/"cst_entity_engine.inc",'''static_cast<GameGraph::_GRAPH_ID>(r.graph),u16(-1),true,r.name.c_str(),r.team);''',
    '''static_cast<GameGraph::_GRAPH_ID>(r.graph),u16(-1),true,r.name.c_str(),r.team,
            r.kind=="npc"?&r.appearance:nullptr);''')
edit(root/"cst_entity_engine.inc",'''        owned.emplace(item.first,CstOwnedReplica{o->ID,o,r.name,r.section});''',
    '''        // Track humans as well as mutants; only the latter can enter
        // physical withdrawal. Never adopt an existing native object.
        owned.emplace(item.first,CstOwnedReplica{o->ID,o,r.name,r.section});
        Msg("[CST entity lifecycle] created kind=%s section=%s name=%s native=%u level=%s",
            r.kind.c_str(),r.section.c_str(),r.name.c_str(),unsigned(o->ID),r.level.c_str());''')
copyfile("ci/human_replication_test.cpp","tests/human_replication_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_human_replication_test tests/human_replication_test.cpp)\nadd_test(NAME human_replication COMMAND cst_human_replication_test)\n")
# Actual game map widgets for peers, not fake ALife IDs or persistent tasks.
copyfile("ci/cst_peer_markers.hpp",root/"cst_peer_markers.hpp")
copyfile("ci/cst_party.hpp","engine/cst_party.hpp")
copyfile("ci/cst_peer_markers.hpp","engine/cst_peer_markers.hpp")
edit(hook,'#include "cst_party.hpp"','#include "cst_party.hpp"\n#include "cst_peer_markers.hpp"')
# Preserve the native panel cancellation introduced by cst240.py.
edit(hook,'void reset_party_view(){native_panel.cancel();party_view={};party_lines.clear();next_party={};}',
    'void reset_party_view(){native_panel.cancel();cst_peer_markers::cache.clear();party_view={};party_lines.clear();next_party={};}')
edit(hook,'!cst_party::parse(buf,party_view)){party_view={};return;}',
    '!cst_party::parse(buf,party_view)){cst_peer_markers::cache.clear();party_view={};return;}\n        cst_peer_markers::cache.publish(party_view,now);')
location=root/"map_location.h"
edit(location,'    u16 m_objectID;','    unsigned m_cst_peer_id=0;\n    u16 m_objectID;')
edit(location,'    CMapLocation(pcstr type, u16 object_id);',
    '''    CMapLocation(pcstr type, u16 object_id,unsigned cst_peer_id=0);
    unsigned CstPeerId()const{return m_cst_peer_id;}
    void CstSetPeer(const shared_str& level,const Fvector& position,const shared_str& name);''')
location=root/"map_location.cpp"
edit(location,'''CMapLocation::CMapLocation(pcstr type, u16 object_id)
    : m_objectID(object_id),
      m_owner_se_object(ai().get_alife() ? ai().alife().objects().object(m_objectID, true) : nullptr)''',
    '''CMapLocation::CMapLocation(pcstr type, u16 object_id,unsigned cst_peer_id)
    : m_cst_peer_id(cst_peer_id),m_objectID(object_id),
      m_owner_se_object(!cst_peer_id&&ai().get_alife() ? ai().alife().objects().object(m_objectID, true) : nullptr)''')
edit(location,'void CMapLocation::CalcPosition()\n{','''void CMapLocation::CstSetPeer(const shared_str& level,const Fvector& position,const shared_str& name)
{
    if(!m_cst_peer_id)return;
    m_cached.m_LevelName=level;
    m_position_global=position;
    m_cached.m_Position.set(position.x,position.z);
    m_cached.m_Actuality=true;
    m_cached.m_Direction.set(0.f,1.f);
    SetHint(name);
    SetSerializable(false);DisablePointer();EnableSpot();
}

void CMapLocation::CalcPosition()
{
    if(m_cst_peer_id)return;''')
edit(location,'const Fvector2& CMapLocation::CalcDirection()\n{','const Fvector2& CMapLocation::CalcDirection()\n{\n    if(m_cst_peer_id)return m_cached.m_Direction;')
edit(location,'void CMapLocation::UpdateSpot(CUICustomMap* map, CMapSpot* sp)\n{','''void CMapLocation::UpdateSpot(CUICustomMap* map, CMapSpot* sp)
{
    // Team spots have no local ALife object or task. Use the same native
    // map transform/visibility and bypass all object/quest lookups.
    if(m_cst_peer_id){
        if(map->MapName()!=GetLevelName())return;
        const auto position=GetPosition();
        m_position_on_map=map->ConvertRealToLocal(position,!map->Heading());
        sp->SetWndPos(m_position_on_map);
        if(!map->IsRectVisible(sp->GetWndRect()))return;
        if(map->Heading()){
            m_position_on_map=map->ConvertRealToLocal(position,true);
            sp->SetWndPos(m_position_on_map);
        }
        map->AttachChild(sp);
        return;
    }''')
edit(location,'    return StringTable().translate(m_hint).c_str();','    if(m_cst_peer_id)return m_hint.c_str();\n    return StringTable().translate(m_hint).c_str();')
manager=root/"map_manager.h"
edit(manager,'    xr_vector<CMapLocation*> m_deffered_destroy_queue;',
    '''    xr_vector<CMapLocation*> m_deffered_destroy_queue;
    xr_vector<CMapLocation*> m_cst_peer_locations;
    void CstSyncPeerLocations();
    void CstClearPeerLocations();''')
edit(manager,'    CMapManager();','    const xr_vector<CMapLocation*>& CstPeerLocations()const{return m_cst_peer_locations;}\n    CMapManager();')
manager=root/"map_manager.cpp"
edit(manager,'#include "map_location.h"','#include "map_location.h"\n#include "cst_peer_markers.hpp"')
edit(manager,'CMapManager::~CMapManager()\n{','CMapManager::~CMapManager()\n{\n    delete_data(m_cst_peer_locations);')
edit(manager,'void CMapManager::OnUIReset()\n{','void CMapManager::OnUIReset()\n{\n    CstClearPeerLocations();')
edit(manager,'void CMapManager::Update()\n{','''void CMapManager::CstClearPeerLocations()
{
    for(auto* spot:m_cst_peer_locations)Destroy(spot);
    m_cst_peer_locations.clear();
}
void CMapManager::CstSyncPeerLocations()
{
    const auto peers=cst_peer_markers::cache.read();
    if(peers.empty()||!IsGameTypeSingle()||
       !m_uiSpotXml.NavigateToNode("mp_friend_location",0)||
       !m_uiSpotXml.NavigateToNode("mp_friend_level_spot",0)||
       !m_uiSpotXml.NavigateToNode("mp_friend_mini_spot",0)){
        CstClearPeerLocations();return;
    }
    for(auto it=m_cst_peer_locations.begin();it!=m_cst_peer_locations.end();){
        const auto id=(*it)->CstPeerId();
        if(std::none_of(peers.begin(),peers.end(),[&](const auto& p){return p.connection==id;})){
            Destroy(*it);it=m_cst_peer_locations.erase(it);
        }else ++it;
    }
    for(const auto& p:peers){
        auto it=std::find_if(m_cst_peer_locations.begin(),m_cst_peer_locations.end(),
            [&](const auto* spot){return spot->CstPeerId()==p.connection;});
        CMapLocation* spot=nullptr;
        if(it==m_cst_peer_locations.end()){
            spot=xr_new<CMapLocation>("mp_friend_location",u16(-1),p.connection);
            m_cst_peer_locations.push_back(spot);
        }else spot=*it;
        Fvector pos;pos.set(p.x,p.y,p.z);
        const auto name=std::string("CST: ")+p.name;
        spot->CstSetPeer(p.map.c_str(),pos,name.c_str());
    }
}

void CMapManager::Update()
{''')
edit(manager,'    delete_data(m_deffered_destroy_queue); // from prev frame\n\n    auto it = Locations().begin();',
    '    delete_data(m_deffered_destroy_queue); // from prev frame\n    CstSyncPeerLocations();\n\n    auto it = Locations().begin();')
edit(root/"ui/UIMap.cpp",'''        if ((*it).actual && MapName() == (*it).location->GetLevelName())
            (*it).location->UpdateLevelMap(this);''',
    '''        if ((*it).actual && MapName() == (*it).location->GetLevelName())
            (*it).location->UpdateLevelMap(this);
    for(auto* peer:Level().MapManager().CstPeerLocations())
        if(MapName()==peer->GetLevelName())peer->UpdateLevelMap(this);''')
edit(root/"ui/UIMap.cpp",'''        (*it).location->UpdateMiniMap(this);''',
    '''        (*it).location->UpdateMiniMap(this);
    for(auto* peer:Level().MapManager().CstPeerLocations())
        peer->UpdateMiniMap(this);''')
edit(root/"map_spot.cpp",'bool CMapSpot::OnMouseDown(int mouse_btn)\n{',
    'bool CMapSpot::OnMouseDown(int mouse_btn)\n{\n    if(m_map_location&&m_map_location->CstPeerId())return false;')
copyfile("ci/peer_markers_test.cpp","tests/peer_markers_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_peer_markers_test tests/peer_markers_test.cpp)\nadd_test(NAME peer_markers COMMAND cst_peer_markers_test)\n")
# Establish a separate main-thread remote-player lifetime boundary before
# the future native object factory. Existing rendering remains fallback.
for folder in (Path("engine"),root):
    copyfile("ci/cst_native_player_lifetime.hpp",folder/"cst_native_player_lifetime.hpp")
edit(hook,'#include "cst_peer_markers.hpp"','#include "cst_peer_markers.hpp"\n#include "cst_native_player_lifetime.hpp"')
edit(hook,'    std::map<unsigned,std::uint64_t> player_bindings;',
    '    std::map<unsigned,std::uint64_t> player_bindings;\n    cst_native_player::Registry native_players;')
edit(hook,'void clear_players() { proxies.clear(); player_failed.clear(); player_bindings.clear(); player_map.clear(); }',
    'void clear_players() { native_players.clear(); proxies.clear(); player_failed.clear(); player_bindings.clear(); player_map.clear(); }')
edit(hook,'        if(count<0) count=0;',
    '        if(count<0||count>3)count=0;')
# Named campaigns must not present a legacy or hidden actor as loaded.
# The historical unnamed-session protocol remains compatible.
edit("src/server.cpp",'        if(!p.level.empty()&&now-p.presence_at<=std::chrono::seconds(3)){',
    '''        const auto* actor=world.actor_registry.current(row.first,now);
        const bool bound=actor&&actor->map==p.level&&actor->alive==p.alive;
        if(!p.level.empty()&&now-p.presence_at<=std::chrono::seconds(3)&&
           (!world.campaign.enabled()||bound)){''')
copyfile("ci/native_player_lifetime_test.cpp","tests/native_player_lifetime_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_player_lifetime_test tests/native_player_lifetime_test.cpp)\nadd_test(NAME native_player_lifetime COMMAND cst_native_player_lifetime_test)\n")
# Dedicated native remote-player object factory. This candidate is compiled
# with the engine, but not called by the presentation loop until local ID
# reservation/release across ALife reload is verified.
copyfile("ci/cst_held_transform.hpp",root/"cst_held_transform.hpp")
copyfile("ci/cst_native_remote_object.inc",root/"cst_native_remote_object.inc")
edit(root/"GameObject.h",'    virtual ~CGameObject();',
    '''    virtual ~CGameObject();
protected:
    bool CstInitRemoteIdentity(u16 id,LPCSTR name,LPCSTR model,IRenderVisual* visual);
    void CstDestroyRemoteIdentity();
public:''')
edit(root/"GameObject.cpp",'void CGameObject::net_Destroy()\n{',
    '''bool CGameObject::CstInitRemoteIdentity(u16 id,LPCSTR name,LPCSTR model,IRenderVisual* visual)
{
    if(m_spawned||renderable.visual||!visual||id==u16(-1))return false;
    cName_set(name);cNameSect_set("cst_remote_player");
    NameVisual=model;renderable.visual=visual;
    m_story_id=ALife::_STORY_ID(-1);m_server_flags.zero();
    m_spawned=true;m_spawn_time=Device.dwFrame;m_bObjectRemoved=false;
    setID(id);setLocal(false);setSVU(false);setReady(true);
    setEnabled(false);setVisible(false);
    spatial.type=0;XFORM().identity();
    return true;
}
void CGameObject::CstDestroyRemoteIdentity()
{
    setVisible(false);setEnabled(false);setReady(false);
    cNameVisual_set(nullptr);
    xr_delete(m_lua_game_object);
    m_spawned=false;
}
void CGameObject::net_Destroy()
{''')
edit(root.parent/"xrEngine/xr_object_list.h",'    IGameObject* Create(pcstr name);',
    '''    IGameObject* Create(pcstr name);
    // Adoption only of an already initialized, nonlocal, unsaved object.
    bool CstAdoptTransient(IGameObject* object);''')
edit(root.parent/"xrEngine/xr_object_list.cpp",'IGameObject* CObjectList::Create(pcstr name)\n{',
    '''bool CObjectList::CstAdoptTransient(IGameObject* object)
{
    if(!object||object->ID()==u16(-1)||object->Local()||object->net_Relevant()||
       object->net_SaveRelevant()||!object->is_spawned()||object->getDestroy()||
       object->H_Parent()||net_Find(object->ID()))return false;
    if(std::find(objects_active.begin(),objects_active.end(),object)!=objects_active.end()||
       std::find(objects_sleeping.begin(),objects_sleeping.end(),object)!=objects_sleeping.end())return false;
    objects_sleeping.push_back(object);
    net_Register(object);
    return true;
}
IGameObject* CObjectList::Create(pcstr name)
{''')
edit(hook,'namespace cst_engine {\nusing Start',
    '#include "GameObject.h"\n#include "xrServer.h"\n#include "cst_native_remote_object.inc"\nnamespace cst_engine {\nusing Start')
# Reserve local IDs using the same allocator as ordinary engine objects.
# A ticket prevents stale destructor callbacks from freeing recycled IDs.
edit(root/"id_generator.h",'    IC VALUE_ID tfGetID(VALUE_ID tValueID = tInvalidValueID)',
    '    IC bool CstHasFreeId()const{return m_available_count!=0;}\n    IC VALUE_ID tfGetID(VALUE_ID tValueID = tInvalidValueID)')
edit(root/"xrServer.h",'    id_generator_type m_tID_Generator;',
    '''    id_generator_type m_tID_Generator;
    xr_map<u16,u64> m_cst_peer_ids;
''')
edit(root/"xrServer.h",'    IC void clear_ids() { m_tID_Generator = id_generator_type(); }',
    '''    IC void clear_ids() {
        // QuickLoad normally removes all client objects before this call.
        if(!m_cst_peer_ids.empty())Msg("! [CST] transient reservations survived ID reset");
        m_cst_peer_ids.clear();
        m_tID_Generator = id_generator_type();
    }
    u16 CstReservePeerId(u64& ticket);
    bool CstOwnsPeerId(u16 id,u64 ticket)const;
    void CstReleasePeerId(u16 id,u64 ticket);''')
edit(root/"xrServer.cpp",'CSE_Abstract* xrServer::ID_to_entity(u16 ID)\n{',
    '''u16 xrServer::CstReservePeerId(u64& ticket)
{
    ticket=0;
    if(m_cst_peer_ids.size()>=6||!m_tID_Generator.CstHasFreeId())return u16(-1);
    const auto id=m_tID_Generator.tfGetID();
    // The allocator must never return a currently registered server entity.
    if(id==u16(-1)||ID_to_entity(id)||m_cst_peer_ids.count(id)){
        Msg("! [CST] local peer ID reservation conflict");return u16(-1);
    }
    // Main-thread-only, process-wide tickets survive replacement of xrServer.
    static u64 next_peer_ticket=0;
    if(++next_peer_ticket==0)++next_peer_ticket;
    m_cst_peer_ids.emplace(id,next_peer_ticket);ticket=next_peer_ticket;
    return id;
}
bool xrServer::CstOwnsPeerId(u16 id,u64 ticket)const
{
    const auto it=m_cst_peer_ids.find(id);
    return ticket&&it!=m_cst_peer_ids.end()&&it->second==ticket;
}
void xrServer::CstReleasePeerId(u16 id,u64 ticket)
{
    if(!CstOwnsPeerId(id,ticket))return;
    m_cst_peer_ids.erase(id);
    if(ID_to_entity(id)){
        Msg("! [CST] peer ID belongs to an engine entity; refusing to free");return;
    }
    m_tID_Generator.vfFreeID(id,Device.TimerAsync());
}
CSE_Abstract* xrServer::ID_to_entity(u16 ID)
{''')
# Level teardown and quickload both enter remove_objects before ID reset.
edit(root/"Level_network.cpp",'void CLevel::remove_objects()\n{',
    '''void CLevel::remove_objects()
{
    // Mark native remote objects before ordinary server destruction events.
    // They intentionally have no server entity and ignore GE_DESTROY.
    for(u32 i=0;i<Objects.o_count();++i){
        auto* object=Objects.o_get_by_iterator(i);
        if(object&&object->cNameSect()=="cst_remote_player"&&
           !object->Local()&&!object->net_SaveRelevant()){
            object->setVisible(false);
            if(!object->getDestroy())object->setDestroy(true);
        }
    }''')
# Keep the historical presence/collision proxy but suppress its render when
# an actual native object is ready. This preserves current HUD focus logic.
edit(hook,'    Remote last{};',
    '    Remote last{};\n    bool native_render=false;')
edit(hook,'if(renderable.visual) GEnv.Render->add_Visual(context,root,renderable.visual,renderable.xform);',
    'if(renderable.visual&&!native_render) GEnv.Render->add_Visual(context,root,renderable.visual,renderable.xform);')
edit(hook,'    cst_native_player::Registry native_players;',
    '''    cst_native_player::Registry native_players;
    std::map<unsigned,std::chrono::steady_clock::time_point> native_retry;
    void retire_native_players(){
        const auto retired=native_players.take_retired();
        if(!g_pGameLevel||native_scope_level!=&Level()||native_scope_server!=Level().Server)return;
        for(const auto& h:retired)
            cst_native_factory::retire(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
    }
    void reset_native_players(){
        native_players.clear();retire_native_players();native_retry.clear();
    }
    bool present_native(CLevel& level,const Remote& p,const std::string& model,
                        std::chrono::steady_clock::time_point now){
        const cst_native_player::Peer key{p.id,p.binding,p.incarnation};
        if(!native_players.contains(key))return false;
        const auto h=native_players.handle(key);
        if(h.id!=cst_native_player::no_object){
            auto* object=cst_native_factory::find(level,static_cast<u16>(h.id),h.instance,h.ticket);
            if(object&&!object->getDestroy()&&object->cNameVisual()==model.c_str()&&object->apply_pose(p))
                return true;
            native_players.detach(key,h);retire_native_players();
        }
        auto& next=native_retry[p.id];
        if(now<next)return false;
        next=now+std::chrono::seconds(1);
        auto* object=cst_native_factory::create(level,p.name,model,p);
        if(!object)return false;
        auto* engine_object=static_cast<IGameObject*>(object);
        const auto instance=reinterpret_cast<std::uintptr_t>(engine_object);
        if(!native_players.attach(key,{object->ID(),instance,object->reservation_ticket()},level.CurrentControlEntity()->ID())){
            cst_native_factory::retire(level,object->ID(),instance,object->reservation_ticket());return false;
        }
        Msg("[CST] native player ready: peer=%u local=%u",p.id,object->ID());
        return true;
    }''')
edit(hook,'void clear_players() { native_players.clear(); proxies.clear();',
    'void clear_players() { reset_native_players(); proxies.clear();')
edit(hook,'        if(player_map!=map.c_str()) { clear_players(); player_map=map.c_str(); }',
    '''        if(player_map!=map.c_str()) { clear_players(); player_map=map.c_str(); }
        std::vector<cst_native_player::Peer> desired;
        const bool native_mode=visuals&&cst_runtime::controller().managed()&&
            cst_profile_verified()&&level.Server&&world_role&&world_role();
        if(native_mode){
            for(int i=0;i<count;++i)desired.push_back({peers[i].id,peers[i].binding,peers[i].incarnation});
            if(!native_players.update(map.c_str(),desired))count=0;
            retire_native_players();
            for(auto it=native_retry.begin();it!=native_retry.end();){
                const bool present=std::any_of(desired.begin(),desired.end(),[&](const auto& p){return p.connection==it->first;});
                if(!present)it=native_retry.erase(it);else ++it;
            }
        }else reset_native_players();''')
edit(hook,'                if(proxy) proxy->move(peer);',
    '''                if(proxy){
                    proxy->native_render=false;
                    proxy->move(peer);
                    if(native_mode&&proxy->ready()&&peer.outfit<profiles.size())
                        proxy->native_render=present_native(level,peer,profiles[peer.outfit].model,now);
                }''')
edit(hook,'} else { proxies.clear(); player_failed.clear(); player_bindings.clear(); }',
    '} else { reset_native_players(); proxies.clear(); player_failed.clear(); player_bindings.clear(); }')
# Native body query for the focused teammate. Keep the existing swept local
# movement constraint, now driven by the actual registered remote transform.
# No global collision-spatial flags or server physics ownership yet.
edit(hook,'#include "cst_native_remote_object.inc"','#include "xrEngine/xr_collide_form.h"\n#include "PhysicsShellHolder.h"\n#include "attachable_item.h"\n#include "cst_native_remote_object.inc"')
edit(hook,'    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){',
    '''    CstRemotePlayerObject* native_body_for(const Remote& p){
        if(!g_pGameLevel)return nullptr;
        const auto h=native_players.handle({p.id,p.binding,p.incarnation});
        if(h.id==cst_native_player::no_object)return nullptr;
        auto* object=cst_native_factory::find(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
        Fvector feet;unsigned motion;
        return object&&object->body_pose(feet,motion)?object:nullptr;
    }
    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){''')
edit(hook,'            if(cst_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit)){',
    '''            auto* native=item.second->native_render?native_body_for(p):nullptr;
            const bool picked=native?native->body_pick(eye,dir,nearest,hit):
                cst_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit);
            if(picked){''')
edit(hook,'        const Remote* obstacle=nullptr;float earliest=1.f;',
    '        bool obstacle=false;Fvector obstacle_feet;float earliest=1.f;')
edit(hook,'''            float t=1.f;
            if(cst_presence::clip(presence_vec(from),presence_vec(to),{p.x,p.y,p.z},h,p.motion,.62f,t)&&t<earliest){
                earliest=t;obstacle=&p;
            }''',
    '''            Fvector feet;feet.set(p.x,p.y,p.z);unsigned motion=p.motion;
            if(item.second->native_render){
                auto* native=native_body_for(p);
                if(native)native->body_pose(feet,motion);
            }
            float t=1.f;
            if(cst_presence::clip(presence_vec(from),presence_vec(to),presence_vec(feet),h,motion,.62f,t)&&t<earliest){
                earliest=t;obstacle=true;obstacle_feet=feet;
            }''')
edit(hook,'normal.set(to.x-obstacle->x,0.f,to.z-obstacle->z);',
    'normal.set(to.x-obstacle_feet.x,0.f,to.z-obstacle_feet.z);')
# Automatic host door observation and guest reconciliation, limited to
# stable non-story doors. No guest-side script commands or lock changes.
edit(hook,'    cst_inter::Snapshot inter_view;',
    '    cst_inter::Snapshot inter_view;\n    cst_inter::DoorConfirmations door_confirmations;')
# Preserve the dynamic world reset and its priority over legacy door data.
edit(hook,'void reset_interactions(){reset_dynamic_view();inter_view={};',
    'void reset_interactions(){reset_dynamic_view();door_confirmations.clear();inter_view={};')
edit(hook,'inter_view={};inter_hud=" | objects: waiting";return;',
    'door_confirmations.clear();inter_view={};inter_hud=" | objects: waiting";return;')
edit(hook,'        unsigned matched=0,different=0,applied=0;',
    '''        if(role!=1||!doors_enabled||dynamic_read)door_confirmations.clear();
        const bool door_sample=role==1&&doors_enabled&&!dynamic_read&&
            door_confirmations.observe(snapshot,map,now);
        unsigned matched=0,different=0,applied=0;''')
edit(hook,'            if(doors_enabled&&!dynamic_read&&cst_inter::may_apply(here,host)){',
    '            if(door_sample&&door_confirmations.allows(here,host)){')
edit(hook,'''                if(auto* door=smart_cast<CPhysicObject*>(candidate->object)){
                    door->anim_time_set(host.phase);++applied;
                }''',
    '''                if(auto* door=smart_cast<CPhysicObject*>(candidate->object)){
                    cst_inter::Object live;
                    if(!door->getDestroy()&&level.Objects.net_Find(door->ID())==candidate->object&&
                       describe_interaction(candidate->object,live)&&
                       live.id==here.id&&door_confirmations.allows(live,host)){
                        door->anim_time_set(host.phase);++applied;
                    }
                }''')
copyfile("ci/door_confirmations_test.cpp","tests/door_confirmations_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_door_confirmations_test tests/door_confirmations_test.cpp)\nadd_test(NAME door_confirmations COMMAND cst_door_confirmations_test)\n")
# Bounded appearance selection using the existing two-slot wire ABI.
# The shared fallback stays independent of host/guest authority role.
for folder in (Path("engine"),root):
    copyfile("ci/cst_player_equipment.hpp",folder/"cst_player_equipment.hpp")
edit(hook,'#include "cst_native_player_lifetime.hpp"','#include "cst_native_player_lifetime.hpp"\n#include "cst_player_equipment.hpp"')
edit(hook,'            if(incarnation)tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,outfit,',
    '''            unsigned current_outfit=outfit;
            if(cst_runtime::controller().managed()){
                const auto visual=actor->cNameVisual();
                std::array<std::string,2> models{{profiles[0].model,profiles[1].model}};
                std::array<bool,2> available{{!models[0].empty()&&FS.exist("$game_meshes$",models[0].c_str()),
                    !models[1].empty()&&FS.exist("$game_meshes$",models[1].c_str())}};
                current_outfit=cst_equipment::choose(visual.c_str()?visual.c_str():"",models,available).slot;
            }
            if(incarnation)tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,current_outfit,''')
# Retire a stale native visual even if replacement proxy allocation fails.
edit(hook,'                const auto& peer=peers[i];',
    '''                const auto& peer=peers[i];
                if(native_mode){
                    const cst_native_player::Peer key{peer.id,peer.binding,peer.incarnation};
                    const auto h=native_players.handle(key);
                    if(h.id!=cst_native_player::no_object){
                        auto* native=cst_native_factory::find(level,static_cast<u16>(h.id),h.instance,h.ticket);
                        if(!native||peer.outfit>=profiles.size()||
                           cst_equipment::mesh_key(native->cNameVisual().c_str()?native->cNameVisual().c_str():"")!=
                           cst_equipment::mesh_key(profiles[peer.outfit].model)){
                            native_players.detach(key,h);retire_native_players();
                            native_retry.erase(key);
                        }
                    }
                }''')
edit(hook,'object->cNameVisual()==model.c_str()&&object->apply_pose(p)',
    'cst_equipment::mesh_key(object->cNameVisual().c_str()?object->cNameVisual().c_str():"")==cst_equipment::mesh_key(model)&&object->apply_pose(p)')
copyfile("ci/player_equipment_test.cpp","tests/player_equipment_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_player_equipment_test tests/player_equipment_test.cpp)\nadd_test(NAME player_equipment COMMAND cst_player_equipment_test)\n")
# Extended appearance wire version. Legacy pose/state verbs and ABI remain.
copyfile("ci/cst_player_equipment.hpp","src/cst_player_equipment.hpp")
edit("src/cst_actor_registry.hpp",'    bool loaded=true;','    bool loaded=true;\n    std::string appearance="-";')
edit("src/cst_actor_registry.hpp",'    void hide(unsigned connection){',
    '''    void appearance(unsigned connection,const std::string& value){
        auto it=actors.find(connection);if(it!=actors.end())it->second.appearance=value;
    }
    void hide(unsigned connection){''')
edit("src/server.cpp",'#include "cst_actor_registry.hpp"','#include "cst_actor_registry.hpp"\n#include "cst_player_equipment.hpp"')
edit("src/server.cpp",'std::string state_line(bool detailed,bool presence=false,bool replica=false)',
    'std::string state_line(bool detailed,bool presence=false,bool replica=false,unsigned appearance=0)')
edit("src/server.cpp",'''            out<<' '<<(fresh?binding->binding:0)<<' '<<(fresh?binding->incarnation:0);''',
    '''            out<<' '<<(fresh?binding->binding:0)<<' '<<(fresh?binding->incarnation:0);
            if(appearance){
                cst_equipment::Presentation visual;
                if(fresh)cst_equipment::parse_presentation(binding->appearance,visual);
                out<<' '<<(appearance==2&&fresh?binding->appearance:visual.mesh);
            }''')
edit("src/server.cpp",'    const bool replica_pose=op=="POSEACTOR2";',
    '    const bool attachment_pose=op=="POSEACTOR4";\n    const bool appearance_pose=op=="POSEACTOR3"||attachment_pose;\n    const bool replica_pose=op=="POSEACTOR2"||appearance_pose;')
edit("src/server.cpp",'''        if(!end(in)) return "ERR invalid_position";
        if(native_actor&&!world.actor_registry.observe''',
    '''        std::string appearance="-";
        if(appearance_pose&&(!(in>>appearance)||!(attachment_pose?cst_equipment::valid_presentation(appearance):cst_equipment::valid_wire(appearance))))return "ERR actor_appearance";
        if(!end(in)) return "ERR invalid_position";
        if(native_actor&&!world.actor_registry.observe''')
edit("src/server.cpp",'        if(!native_actor)world.actor_registry.hide(id);',
    '        if(native_actor)world.actor_registry.appearance(id,appearance);\n        else world.actor_registry.hide(id);')
edit("src/server.cpp",'if(combined)return state_line(true,presence,replica_pose);',
    'if(combined)return state_line(true,presence,replica_pose,appearance_pose?(attachment_pose?2u:1u):0u);')
edit("src/server.cpp",'    if(op=="STATE4" && end(in))return state_line(true,true,true);',
    '    if(op=="STATE6" && end(in))return state_line(true,true,true,2);\n    if(op=="STATE5" && end(in))return state_line(true,true,true,1);\n    if(op=="STATE4" && end(in))return state_line(true,true,true);')
edit("src/remote_players.hpp",'uint64_t binding=0,incarnation=0; };',
    'uint64_t binding=0,incarnation=0; std::string appearance="-"; };')
p=Path("src/remote_players.hpp")
p.write_text('#include "cst_player_equipment.hpp"\n'+p.read_text(encoding="utf-8"),encoding="utf-8")
edit(p,'bool require_replica=false) {','bool require_replica=false,bool require_appearance=false) {')
edit(p,'Pose p{};bool has_replica=false;','Pose p{};bool has_replica=false,has_appearance=false;')
edit(p,'''!replica_number(incarnation,p.incarnation)||(!p.binding!=!p.incarnation)||
                       (in>>word))return false;
                    has_replica=true;''',
    '''!replica_number(incarnation,p.incarnation)||(!p.binding!=!p.incarnation))return false;
                    has_replica=true;in>>std::ws;
                    if(!in.eof()){
                        if(!(in>>p.appearance)||!cst_equipment::valid_presentation(p.appearance)||(in>>word))return false;
                        has_appearance=true;
                    }''')
edit(p,'if(require_replica&&!has_replica)return false;',
    'if((require_replica&&!has_replica)||(require_appearance&&!has_appearance))return false;')
edit(p,'a.binding!=b.binding||a.incarnation!=b.incarnation)return false;',
    '''a.binding!=b.binding||a.incarnation!=b.incarnation)return false;
        // Appearance includes held items, attachments, torch, health and
        // view direction. Only the canonical mesh prefix is a model change.
        if(a.appearance.compare(0,a.appearance.find_first_of("@+%~"),
            b.appearance,0,b.appearance.find_first_of("@+%~"))!=0)return false;''')
bridge=Path("src/bridge.cpp")
edit(bridge,'bool replica_stream=false;','bool replica_stream=false,appearance_stream=false;')
edit(bridge,'replica_stream?"STATE4":"STATE2"','appearance_stream?"STATE6":replica_stream?"STATE4":"STATE2"')
edit(bridge,'''if(p.rfind("POSEACTOR2 ",0)==0){replica_stream=true;motion=p;}''',
    '''if(p.rfind("POSEACTOR4 ",0)==0){appearance_stream=replica_stream=true;motion=p;}
            else if(p.rfind("POSEACTOR2 ",0)==0){appearance_stream=false;replica_stream=true;motion=p;}''')
edit(bridge,'{replica_stream=false;motion=p;}','{appearance_stream=replica_stream=false;motion=p;}')
edit(bridge,'cst::parse(reply,poses,replica_stream)','cst::parse(reply,poses,replica_stream,appearance_stream)')
edit(bridge,'command== "STATE4"||' if 'command== "STATE4"||' in bridge.read_text(encoding="utf-8") else 'command=="STATE4"||',
    'command=="STATE4"||command=="STATE5"||command=="STATE6"||command.rfind("POSEACTOR3 ",0)==0||command.rfind("POSEACTOR4 ",0)==0||')
# Derive new ABI declarations from the existing size-checked exports.
header=Path("src/bridge.h")
s=header.read_text(encoding="utf-8")
a=s.index("struct CstReplicaPresence {");b=s.index("};",a)+2
decl=s[a:b].replace("CstReplicaPresence","CstAppearancePresence").replace(" };"," char appearance[161]; };")
if "appearance[161]" not in decl:raise RuntimeError("Appearance ABI layout")
edit(header,s[a:b],s[a:b]+"\n"+decl)
edit(header,'CST_API void cst_stop();',
    '''CST_API int cst_pose_appearance(const char* level,float x,float y,float z,float yaw,unsigned motion,unsigned outfit,
    const char* faction,unsigned alive,unsigned native_id,unsigned long long incarnation,const char* appearance);
CST_API int cst_remote_appearance(const char* level,CstAppearancePresence* output,unsigned capacity);
CST_API void cst_stop();''')
s=bridge.read_text(encoding="utf-8")
def appearance_export(name):
    a=s.index("int "+name+"(");b=s.index("\n}",a)+2;return s[a:b]
pose=appearance_export("cst_pose_replica").replace("cst_pose_replica(","cst_pose_appearance(").replace("unsigned long long incarnation){","unsigned long long incarnation,const char* appearance){").replace("if(stop||","if(!appearance||!cst_equipment::valid_presentation(appearance)||stop||",1).replace('"POSEACTOR2 "','"POSEACTOR4 "').replace("<<incarnation;","<<incarnation<<' '<<appearance;")
read=appearance_export("cst_remote_replicas").replace("cst_remote_replicas(","cst_remote_appearance(").replace("CstReplicaPresence","CstAppearancePresence").replace("==152","==320").replace("o.incarnation=p.incarnation;","o.incarnation=p.incarnation;\n            const auto& appearance=p.appearance;\n            if(!cst_equipment::valid_presentation(appearance))return -1;\n            std::memcpy(o.appearance,appearance.c_str(),appearance.size()+1);")
if "POSEACTOR4" not in pose or "appearance[161]" not in decl or "o.appearance" not in read or "<<appearance" not in pose:raise RuntimeError("Appearance ABI generation")
with bridge.open("a",encoding="utf-8") as f:f.write("\n"+pose+"\n"+read+"\n")
edit(hook,'using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned,unsigned,unsigned long long);',
    'using Tick = int (*)(const char*, float,float,float,float,unsigned,unsigned,const char*,unsigned,unsigned,unsigned long long,const char*);')
edit(hook,'std::uint64_t binding,incarnation; };','std::uint64_t binding,incarnation; char appearance[161]; };')
edit(hook,'static_assert(sizeof(Remote)==152,"CST replica ABI mismatch");','static_assert(sizeof(Remote)==320,"CST appearance ABI mismatch");')
edit(hook,'GetProcAddress(module,"cst_pose_replica")','GetProcAddress(module,"cst_pose_appearance")')
edit(hook,'GetProcAddress(module,"cst_remote_replicas")','GetProcAddress(module,"cst_remote_appearance")')
# Resolve only against installed outfit definitions and known defaults.
edit(hook,'    const cst_profile::Profile& profile;','    const cst_profile::Profile profile;')
edit(hook,'    const unsigned outfit;','    const unsigned outfit;\n    const std::string& model_path()const{return profile.model;}')
edit(hook,'    cst_profile::Profiles profiles;',
    '''    cst_profile::Profiles profiles;
    cst_equipment::Catalog appearance_catalog;
    bool appearance_catalog_ready=false;
    void configure_appearance(CActor& actor){
        if(!appearance_catalog_ready&&pSettings){
            appearance_catalog.clear();
            for(const auto& profile:profiles)appearance_catalog.add(profile.model);
            for(const auto* section:pSettings->sections()){
                if(section&&section->Name.c_str()&&pSettings->line_exist(section->Name.c_str(),"actor_visual")){
                    const auto* asset=pSettings->r_string(section->Name.c_str(),"actor_visual");
                    if(asset&&*asset)appearance_catalog.add(asset);
                }
            }
            appearance_catalog_ready=true;
        }
        const auto base=actor.GetDefaultVisualOutfit();
        if(base.c_str())appearance_catalog.add(base.c_str());
    }
    std::map<unsigned,std::string> player_models;''')
edit(hook,'            unsigned current_outfit=outfit;',
    '            configure_appearance(*actor);\n            std::string appearance="-";\n            unsigned current_outfit=outfit;')
edit(hook,'                const auto visual=actor->cNameVisual();',
    '''                const auto visual=actor->cNameVisual();
                const auto mesh=cst_equipment::mesh_key(visual.c_str()?visual.c_str():"");
                if(cst_equipment::valid_wire(mesh)&&appearance_catalog.contains(mesh))appearance=mesh;''')
edit(hook,'key&&*key?key:"-",actor->g_Alive()?1u:0u,actor->ID(),incarnation);',
    'key&&*key?key:"-",actor->g_Alive()?1u:0u,actor->ID(),incarnation,cst_equipment::presentation(appearance,cst_attachment::observe(*actor)).c_str());')
edit(hook,'                const auto& peer=peers[i];',
    '''                const auto& peer=peers[i];
                if(peer.outfit>=profiles.size())continue;
                auto selected_profile=profiles[peer.outfit];
                cst_equipment::Presentation presentation;
                cst_equipment::parse_presentation(peer.appearance,presentation);
                const auto requested=appearance_catalog.resolve(presentation.mesh,selected_profile.model);
                if(!requested.empty()&&FS.exist("$game_meshes$",requested.c_str()))selected_profile.model=requested;
                auto& known_model=player_models[peer.id];
                if(known_model!=selected_profile.model){
                    proxies.erase(peer.id);player_failed.erase(peer.id);known_model=selected_profile.model;
                }''')
edit(hook,'cst_equipment::mesh_key(profiles[peer.outfit].model)){','cst_equipment::mesh_key(selected_profile.model)){')
edit(hook,'new Proxy(*actor->GetSpatialData().space,nullptr,profiles[peer.outfit],peer.outfit,animate,true)',
    'new Proxy(*actor->GetSpatialData().space,nullptr,selected_profile,peer.outfit,animate,true)')
edit(hook,'present_native(level,peer,profiles[peer.outfit].model,now);','present_native(level,peer,selected_profile.model,now);')
edit(hook,'void clear_players() { reset_native_players(); proxies.clear();','void clear_players() { reset_native_players(); player_models.clear(); proxies.clear();')
edit(hook,'if(!present)it=player_bindings.erase(it);else ++it;',
    'if(!present){player_models.erase(it->first);it=player_bindings.erase(it);}else ++it;')
edit(hook,'} else { reset_native_players(); proxies.clear(); player_failed.clear(); player_bindings.clear(); }',
    '} else { reset_native_players(); player_models.clear(); proxies.clear(); player_failed.clear(); player_bindings.clear(); }')
# Extend the existing bounded native graph route to the confirmed standalone
# human subset. Full snapshots and unique native identities are mandatory.
for folder in (Path("src"),Path("engine"),root):
    census=folder/"cst_zone_census.hpp"
    edit(census,'struct Tracker {','''inline bool human_movable(const Row& local,const Row& remote,const Census& here,const Census& host){
    return here.complete&&host.complete&&valid(here)&&valid(host)&&compatible(here,host)&&
        valid(local)&&valid(remote)&&human_appearance(local)&&human_appearance(remote)&&
        key(local)==key(remote)&&local.name==remote.name&&local.team==remote.team&&local.team!=255&&
        local.graph!=remote.graph&&local.graph<here.vertices&&remote.graph<host.vertices&&
        local.level!=here.scope&&remote.level!=here.scope&&local.level!=host.scope&&remote.level!=host.scope&&
        cst_detail::equal(local.appearance,remote.appearance);
}
struct Tracker {''')
for folder in (Path("engine"),root):
    authority=folder/"cst_alife_authority.hpp"
    edit(authority,'a.alive==b.alive&&a.squad==b.squad&&a.site==b.site&&a.members==b.members;',
        '''a.alive==b.alive&&a.squad==b.squad&&a.site==b.site&&a.members==b.members&&
        (a.kind!="npc"||cst_detail::equal(a.appearance,b.appearance));''')
edit(zone,'''        std::map<std::string,cst_zone::Row> locals;
        for(const auto& row:rows)if(row.free_movement)locals.emplace(cst_zone::key(row),row);''',
    '''        cst_authority::Index route_local(census.rows),route_host(request.remote.census.rows);
        std::map<std::string,cst_zone::Row> locals;
        for(const auto& row:rows)if(row.free_movement||cst_zone::human_appearance(row))
            locals.emplace(cst_zone::key(row),row);''')
edit(zone,'''            if(!confirmed.count(key))continue;
            auto local=locals.find(key);auto candidate=candidates.find(key);
            if(local==locals.end()||candidate==candidates.end()||candidate->second.size()!=1||
                !cst_zone::movable(local->second,remote,census,request.remote.census))continue;
            auto* object=candidate->second.front();
            if(!cst_zone_free(object)||!graph.valid_vertex_id(remote.graph)||
                object->m_tGraphID!=local->second.graph||!graph.accessible(remote.graph))continue;''',
    '''            const bool human=remote.kind=="npc";
            if(!observed||!report.complete||!history.confirmed.count(key)||
               (!human&&!confirmed.count(key))||!route_local.find(key)||!route_host.find(key))continue;
            auto local=locals.find(key);auto candidate=candidates.find(key);
            if(local==locals.end()||candidate==candidates.end()||candidate->second.size()!=1)continue;
            const auto& l=local->second;
            if(human?!cst_zone::human_movable(l,remote,census,request.remote.census):
                !cst_zone::movable(l,remote,census,request.remote.census))continue;
            auto* object=candidate->second.front();
            if(!object||!graph.valid_vertex_id(remote.graph)||!graph.valid_vertex_id(object->m_tGraphID)||
                object->m_tGraphID!=l.graph||!graph.accessible(remote.graph)||
                cst_zone_name(object)!=l.name||l.section!=object->s_name.c_str()||object->s_team!=l.team)continue;
            if(human){
                auto live=l;live.appearance={};
                cst_capture_human(object,live);
                if(!cst_zone::human_movable(live,remote,census,request.remote.census))continue;
            }else if(!cst_zone_free(object))continue;''')
# Native info-portions are persistent story predicates used by Lua scripts.
# Observe the actor's original registry; do not invoke TransferInfo or Lua.
# Old journals remain readable, and the optional F extension is bounded so
# all four journals still fit the existing transport capacity.
for folder in (Path("src"),root):
    story=folder/"cst_story.hpp"
    edit(story,'#include <map>','#include <map>\n#include <set>')
    edit(story,'    std::map<std::string,Task> tasks;',
        '''    std::map<std::string,Task> tasks;
    static constexpr unsigned flag_limit=384;
    bool flags_observed=false,flags_complete=false;
    std::set<std::string> flags;''')
    edit(story,'complete==j.complete&&tasks==j.tasks;',
        'complete==j.complete&&tasks==j.tasks&&flags_observed==j.flags_observed&&flags_complete==j.flags_complete&&flags==j.flags;')
    edit(story,'    size_t total=0;',
        '''    if(j.flags.size()>Journal::flag_limit||(!j.flags_observed&&(j.flags_complete||!j.flags.empty())))return false;
    for(const auto& flag:j.flags)if(!token(flag)||flag=="-")return false;
    size_t total=0;''')
    edit(story,'''    for(const auto& row:j.tasks)out<<' '<<row.first<<' '<<row.second.type<<' '<<row.second.active<<' '<<row.second.goals;''',
        '''    for(const auto& row:j.tasks)out<<' '<<row.first<<' '<<row.second.type<<' '<<row.second.active<<' '<<row.second.goals;
    if(j.flags_observed){
        out<<" F "<<j.flags_complete<<' '<<j.flags.size();
        for(const auto& flag:j.flags)out<<' '<<flag;
    }''')
    edit(story,'''    if(!valid(j))return false;
    output=std::move(j);return true;''',
        '''    in>>std::ws;
    if(!in.eof()&&in.peek()=='F'){
        std::string tag;unsigned complete,n;
        if(!(in>>tag>>complete>>n)||tag!="F"||complete>1||n>Journal::flag_limit)return false;
        j.flags_observed=true;j.flags_complete=complete!=0;
        for(unsigned i=0;i<n;++i){
            std::string flag;
            if(!(in>>flag)||!j.flags.insert(flag).second)return false;
        }
    }
    if(!valid(j))return false;
    output=std::move(j);return true;''')
    edit(story,'v.kind!="selection"&&v.kind!="removed")',
        'v.kind!="selection"&&v.kind!="removed"&&v.kind!="flag_on"&&v.kind!="flag_off")')
    # Only complete consecutive observations in the same loaded map
    # produce changes. New joins, missing scans and partial sets are baselines.
    edit(story,'                if(old.active!=j.active)event("-", "active",old.active,j.active);'.replace('"-", "active"','"-","active"'),
        '''                if(old.active!=j.active)event("-","active",old.active,j.active);
                if(old.map==j.map&&old.flags_observed&&j.flags_observed&&old.flags_complete&&j.flags_complete){
                    for(const auto& flag:j.flags)if(!old.flags.count(flag))event(flag,"flag_on","0","1");
                    for(const auto& flag:old.flags)if(!j.flags.count(flag))event(flag,"flag_off","1","0");
                }''')
    edit(story,'inline bool full_aligned(const Journal& host,const Journal& guest){',
        '''struct FlagReport {
    bool available=false,complete=false;
    unsigned matched=0,host_only=0,guest_only=0;
};
inline FlagReport compare_flags(const Journal& host,const Journal& guest){
    FlagReport r;
    r.available=host.flags_observed&&guest.flags_observed;
    if(!r.available)return r;
    r.complete=host.flags_complete&&guest.flags_complete;
    for(const auto& flag:host.flags){
        if(guest.flags.count(flag))++r.matched;
        else if(guest.flags_complete)++r.host_only;
    }
    if(host.flags_complete)for(const auto& flag:guest.flags)
        if(!host.flags.count(flag))++r.guest_only;
    return r;
}
inline bool full_aligned(const Journal& host,const Journal& guest){
    if(host.flags_observed||guest.flags_observed){
        const auto flags=compare_flags(host,guest);
        if(!flags.complete||flags.host_only||flags.guest_only)return false;
    }''')
edit(hook,'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "alife_registry_wrappers.h"')
edit(hook,'e.kind=="removed"||e.kind=="active")',
    'e.kind=="removed"||e.kind=="active"||e.kind=="flag_on"||e.kind=="flag_off")')
edit(hook,'        story_local=j;const auto scan=cst_story::scan(j);',
    '''        // Read a native ALife info registry only for the current actor.
        // objects_ptr does not create missing entries in the ALife registry.
        auto* info_actor=smart_cast<CActor*>(level.CurrentEntity());
        if(info_actor&&level.CurrentControlEntity()==info_actor&&ai().get_alife()&&info_actor->m_known_info_registry){
            const auto* flags=info_actor->m_known_info_registry->registry().objects_ptr(info_actor->ID());
            if(flags){
                j.flags_observed=j.flags_complete=true;
                for(const auto& item:*flags){
                    const char* flag=item.info_id.c_str();
                    if(!flag||!cst_story::token(flag)||std::string(flag)=="-"){
                        j.flags_complete=false;continue;
                    }
                    if(j.flags.count(flag))continue;
                    if(j.flags.size()>=cst_story::Journal::flag_limit){
                        j.flags_complete=false;continue;
                    }
                    j.flags.insert(flag);
                }
            }
        }
        story_local=j;const auto scan=cst_story::scan(j);''')
edit(hook,'            story_apply_focus(level,j,h->second.journal);',
    '''            const auto flags=cst_story::compare_flags(h->second.journal,j);
            if(!flags.available)story_hud+=" | Script flags unavailable";
            else{
                story_hud+=" | Script flags matched "+std::to_string(flags.matched)+
                    " H/G only "+std::to_string(flags.host_only)+"/"+std::to_string(flags.guest_only);
                if(!flags.complete)story_hud+=" (partial)";
            }
            story_apply_focus(level,j,h->second.journal);''')
# Cooperative quest execution: optional native completion gate for a narrow
# subset of existing non-root story objectives with declarative conditions.
# Native UpdateState still evaluates local conditions. Never call SetTaskState
# from a network packet or synthesize quest rewards/flags.
for folder in (Path("src"),root):
    copyfile("ci/cst_quest_execution.hpp",folder/"cst_quest_execution.hpp")
edit(hook,'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_quest_execution.hpp"')
edit(hook,'    void reset_story_view(){',
    '    void reset_story_view(){\n        cst_quest_execution::gate.clear();')
edit(hook,'        if(cmd=="progress"){quest_progress_console();return;}',
    '''        if(cmd=="execution on"||cmd=="execution off"){
            cst_quest_execution::gate.enable(cmd=="execution on");
            Msg("[CST quest] Native completion coordination %s (experimental, guest only)",
                cst_quest_execution::gate.enabled()?"enabled":"disabled");
            return;
        }
        if(cmd=="progress"){quest_progress_console();return;}''')
edit(hook,'list | compare | progress | follow on | follow off | ready | unready | anchor',
    'list | compare | progress | execution on | execution off | follow on | follow off | ready | unready | anchor')
edit(hook,'        story_view=std::move(v);',
    '''        if(world_role&&world_role()==1)
            cst_quest_execution::gate.publish(v,map);
        else cst_quest_execution::gate.clear();
        if(cst_quest_execution::gate.enabled()&&world_role&&world_role()==1)
            story_hud+=" | Native quest coordination ON";
        story_view=std::move(v);''')
edit(hook,'story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";quest_notice="Shared quests: waiting";return;',
    'cst_quest_execution::gate.clear();story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";quest_notice="Shared quests: waiting";return;')
manager=root/"GametaskManager.cpp"
edit(manager,'#include "GameTask.h"','#include "GameTask.h"\n#include "cst_quest_execution.hpp"')
edit(manager,'''                if ((state == eTaskStateFail) || (state == eTaskStateCompleted))
                    SetTaskState(t, state, i);''',
    '''                // Only delay an ordinary locally justified completion.
                // CGameTaskManager is a friend of SGameTaskObjective.
                // No root task, Lua predicates, scripted side effects or
                // info-portion grants are eligible for this first gate.
                if(state==eTaskStateCompleted&&i!=ROOT_TASK_OBJECTIVE&&
                   t->GetTaskType()==eTaskTypeStoryline&&
                   !obj.m_completeInfos.empty()&&obj.m_failInfos.empty()&&
                   obj.m_complete_lua_functions.empty()&&obj.m_fail_lua_functions.empty()&&
                   obj.m_lua_functions_on_complete.empty()&&obj.m_lua_functions_on_fail.empty()&&
                   obj.m_infos_on_complete.empty()&&obj.m_infos_on_fail.empty()&&
                   !obj.m_pScriptHelper.not_empty()&&
                   !cst_quest_execution::gate.permits(Level().name().c_str()?Level().name().c_str():"",
                       t->m_ID.c_str()?t->m_ID.c_str():"",static_cast<unsigned>(t->GetTaskType()),
                       static_cast<unsigned>(objectives),static_cast<unsigned>(i)))continue;
                if ((state == eTaskStateFail) || (state == eTaskStateCompleted))
                    SetTaskState(t, state, i);''')
# Native per-participant condition: extend the bounded POSEACTOR4
# presentation token without changing the existing bridge ABI. Old tokens
# remain readable; all peers need the same updated build for the extension.
# ActorCondition.h and Inventory.h already enter via the original inventory
# and native stash overlays. Do not duplicate their include anchors.
edit(hook,'#include "cst_player_equipment.hpp"','#include "cst_player_equipment.hpp"\n#include "CharacterPhysicsSupport.h"')
edit(hook,'cst_equipment::presentation(appearance,cst_attachment::observe(*actor)).c_str()',
    '''cst_equipment::actor_presentation(appearance,cst_attachment::observe(*actor),
                    {true,actor->g_Alive()?cst_equipment::quantize(actor->conditions().GetHealth()):0u,
                    cst_equipment::quantize(actor->conditions().GetPower()),
                    cst_equipment::quantize(actor->conditions().GetRadiation()),
                    static_cast<unsigned>(std::min<std::size_t>(actor->inventory().m_all.size(),65535)),
                    actor->get_money()}).c_str()''')
# The existing actor registry binds each presentation to the submitting
# connection. Reject health inconsistent with its native life state.
edit("src/server.cpp",'        if(!end(in)) return "ERR invalid_position";\n        if(native_actor&&!world.actor_registry.observe',
    '''        if(attachment_pose){
            cst_equipment::Presentation state;
            if(!cst_equipment::parse_presentation(appearance,state)||
                (state.actor.present&&!alive&&state.actor.health))return "ERR actor_condition";
        }
        if(!end(in)) return "ERR invalid_position";
        if(native_actor&&!world.actor_registry.observe''')
# Native entity integration: make engine object creation independent of
# the fallback visual. Publish the native object only after adoption.
edit(hook,'if(object&&!object->getDestroy()&&cst_equipment::mesh_key',
    'if(object&&object->matches_peer(key)&&!object->getDestroy()&&cst_equipment::mesh_key')
edit(hook,'return object&&object->body_pose(feet,motion)?object:nullptr;',
    'return object&&object->matches_peer({p.id,p.binding,p.incarnation})&&object->body_pose(feet,motion)?object:nullptr;')
edit(hook,'                if(native_mode){\n                    const cst_native_player::Peer key{peer.id,peer.binding,peer.incarnation};',
    '''                // Native objects are primary. A failed fallback visual
                // allocation must not prevent native creation or updates.
                const bool native_present=native_mode&&present_native(level,peer,selected_profile.model,now);
                if(native_mode){
                    const cst_native_player::Peer key{peer.id,peer.binding,peer.incarnation};''')
edit(hook,'''                if(proxy){
                    proxy->native_render=false;
                    proxy->move(peer);
                    if(native_mode&&proxy->ready()&&peer.outfit<profiles.size())
                        proxy->native_render=present_native(level,peer,selected_profile.model,now);
                }''',
    '''                if(proxy){
                    proxy->native_render=native_present;
                    proxy->move(peer);
                }''')
# Report actual movement flags and native physical environment from each
# owning CActor. Remote replicas retain the sender's surface height.
# CharacterPhysicsSupport.h is included with the equipment extension above.
edit(hook,'    void configure_appearance(CActor& actor){',
    '''    static cst_equipment::Grounding observe_grounding(CActor& actor){
        using G=cst_equipment::Grounding;
        if(!actor.g_Alive())return G::unknown;
        const auto state=actor.MovingState();
        auto* physics=actor.character_physics_support();
        auto* movement=physics?physics->movement():nullptr;
        if(!movement)return G::unknown;
        const auto environment=movement->Environment();
        if((state&mcClimb)||environment==CPHMovementControl::peAtWall)return G::climb;
        if(state&(mcLanding|mcLanding2))return G::landing;
        if(state&mcJump)return G::jump;
        if(state&mcFall)return G::fall;
        if(environment==CPHMovementControl::peInAir)return G::air;
        if(environment==CPHMovementControl::peOnGround)return G::ground;
        return G::unknown;
    }
    void configure_appearance(CActor& actor){''')
edit(hook,'actor->get_money()}).c_str()',
    'actor->get_money(),observe_grounding(*actor)}).c_str()')
# Native interaction: select registered players even when no fallback proxy
# could be allocated. Preserve original player name and faction for callers.
edit(hook,'    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){',
    '''    std::string native_focus_status;
    cst_native_player::Fresh native_focus_fresh;
    bool player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){
        native_focus_status.clear();native_focus_fresh.clear();
        if(!std::isfinite(range)||range<=0.f)return false;
        CstRemotePlayerObject* selected=nullptr;
        std::string selected_name,selected_faction;
        float nearest=range;
        if(g_pGameLevel){
            for(const auto& item:native_players.entries()){
                const auto& entry=item.second;
                const auto& h=entry.handle;
                if(h.id==cst_native_player::no_object)continue;
                auto* object=cst_native_factory::find(Level(),static_cast<u16>(h.id),h.instance,h.ticket);
                std::string candidate_name,candidate_faction;
                float hit=nearest;
                if(!object||!object->interaction_identity(entry.peer,candidate_name,candidate_faction)||
                   !object->body_pick(eye,dir,nearest,hit))continue;
                nearest=hit;selected=object;
                selected_name=std::move(candidate_name);selected_faction=std::move(candidate_faction);
            }
        }
        // A genuine closer fallback peer may still be selected. Never
        // select the raw proxy of an existing native body a second time.
        std::string fallback_name,fallback_faction;
        if(nearest>0.f&&proxy_player_target(eye,dir,nearest,fallback_name,fallback_faction)){
            name=std::move(fallback_name);faction=std::move(fallback_faction);return true;
        }
        if(!selected)return false;
        name=selected_name;faction=selected_faction;
        native_focus_status="Player: "+selected_name;
        const auto& state=selected->observed_actor_state();
        if(state.present){
            native_focus_status+=" | HP "+std::to_string((state.health+5)/10)+"%";
            native_focus_status+=" | Stamina "+std::to_string((state.power+5)/10)+"%";
        }else native_focus_status+=" | Condition unavailable";
        native_focus_fresh.observe();
        return true;
    }
    bool proxy_player_target(const Fvector& eye,const Fvector& dir,float range,std::string& name,std::string& faction){''')
edit(hook,'''            auto* native=item.second->native_render?native_body_for(p):nullptr;
            const bool picked=native?native->body_pick(eye,dir,nearest,hit):
                cst_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit);''',
    '''            if(item.second->native_render||native_body_for(p))continue;
            const bool picked=cst_presence::aim(presence_vec(eye),presence_vec(dir),{p.x,p.y,p.z},p.motion,nearest,hit);''')
edit(hook,'void reset_native_players(){\n        native_players.clear();',
    'void reset_native_players(){\n        native_focus_status.clear();native_focus_fresh.clear();native_players.clear();')
edit(hook,'            row(quest_notice.c_str());',
    '''            row(quest_notice.c_str());
            if(native_focus_fresh.current()&&!native_focus_status.empty())row(native_focus_status.c_str());''')
# Camera observation is optional and cannot change the remote actor's
# native animation or interaction state. The original owner supplies it.
edit(hook,'#include "CharacterPhysicsSupport.h"','#include "CharacterPhysicsSupport.h"\n#include "xrEngine/CameraBase.h"')
edit(hook,'    static cst_equipment::Grounding observe_grounding(CActor& actor){',
    '''    static cst_equipment::Look observe_player_look(CActor& actor){
        if(!actor.g_Alive())return {};
        const auto* camera=actor.cam_Active();
        if(!camera)return {};
        const auto direction=camera->Direction();
        return cst_equipment::observe_look(direction.x,direction.y,direction.z);
    }
    static cst_equipment::Grounding observe_grounding(CActor& actor){''')
edit(hook,'actor->get_money(),observe_grounding(*actor)}).c_str()',
    'actor->get_money(),observe_grounding(*actor),observe_player_look(*actor)}).c_str()')
# NPC-facing read-only presence API. Native visual/enemy memory requires
# CEntityAlive; do not cast transient CGameObject peers to living actors.
# Lua scripts can opt into this separate roster query without modifying the
# original actor singleton, dialogue state, AI relations or saved world.
level_script=root/"level_script.cpp"
edit(level_script,'#include "Level.h"',
    '#include "Level.h"\n#include "ai/stalker/ai_stalker.h"\n#include "cst_native_player_lifetime.hpp"')
edit(level_script,'LPCSTR command_line() { return Core.Params; }',
    '''// Return a table of plain values; never hand Lua a transient object pointer.
static luabind::object cst_npc_players(unsigned observer_id,float radius)
{
    auto* lua=GEnv.ScriptEngine->lua();
    auto result=luabind::newtable(lua);
    if(!g_pGameLevel||!IsGameTypeSingle()||observer_id>=65535||!Level().Server||
       !Level().game_configured)return result;
    auto* npc=smart_cast<CAI_Stalker*>(Level().Objects.net_Find(static_cast<u16>(observer_id)));
    if(!npc||npc->getDestroy()||!npc->g_Alive())return result;
    const auto& pos=npc->Position();
    const auto peers=cst_native_player::recognition.nearby(
        reinterpret_cast<std::uintptr_t>(&Level()),{pos.x,pos.y,pos.z,0.f},radius,
        [&](const cst_native_player::Presence& peer){
            const auto id=static_cast<u16>(peer.handle.id);
            auto* object=Level().Objects.net_Find(id);
            return object&&reinterpret_cast<std::uintptr_t>(object)==peer.handle.instance&&
                object!=Level().CurrentControlEntity()&&!object->getDestroy()&&object->getVisible()&&
                !Level().Server->ID_to_entity(id)&&Level().Server->CstOwnsPeerId(id,peer.handle.ticket);
        });
    unsigned index=1;
    for(const auto& row:peers){
        auto entry=luabind::newtable(lua);
        entry["connection"]=row.presence.peer.connection;
        entry["binding"]=std::to_string(row.presence.peer.binding).c_str();
        entry["incarnation"]=std::to_string(row.presence.peer.incarnation).c_str();
        entry["name"]=row.presence.name.c_str();
        entry["faction"]=row.presence.faction.c_str();
        entry["distance"]=row.distance;
        result[index++]=entry;
    }
    return result;
}
LPCSTR command_line() { return Core.Params; }''')
edit(level_script,'        def("get_target_obj", &g_get_target_obj),',
    '        def("cst_npc_players", &cst_npc_players),\n        def("get_target_obj", &g_get_target_obj),')
# Automatic native inventory observations, independently of the test
# cache ledger. No item creation, removal, or ownership transfer.
for folder in (Path("src"),Path("engine"),root):
    copyfile("ci/cst_native_inventory.hpp",folder/"cst_native_inventory.hpp")
edit("src/server.cpp",'    if(op=="INVREAD" && end(in))',
    '''    if(op=="NATIVEINVPUT")return world.actor_registry.inventory_submit(id,in);
    if(op=="NATIVEINVREAD"){
        unsigned target=0;
        if(!(in>>target)||!target||!end(in))return "ERR native_inventory_request";
        return world.actor_registry.inventory_view(id,target);
    }
    if(op=="INVREAD" && end(in))''')
# Keep a separate latest-only mailbox, so a ground observation cannot
# overwrite a personal inventory observation or vice versa.
edit(bridge,'std::string inv_pending,inv_result,inv_scan;',
    'std::string inv_pending,inv_result,inv_scan,native_inv_scan;')
edit(bridge,'inv_pending.clear();inv_scan.clear();inv_busy=false;',
    'inv_pending.clear();inv_scan.clear();native_inv_scan.clear();inv_busy=false;')
edit(bridge,'std::string inv_cmd,ground_scan;','std::string inv_cmd,ground_scan,personal_scan;')
edit(bridge,'ground_scan.swap(inv_scan);','ground_scan.swap(inv_scan);personal_scan.swap(native_inv_scan);')
edit(bridge,'            if(!ground_scan.empty()&&self==host){',
    '''            if(!personal_scan.empty()){
                if(!exchange(s.fd,personal_scan,reply)){report("ERROR native inventory exchange");return;}
            }
            if(!ground_scan.empty()&&self==host){''')
edit(bridge,'s.rfind("INVSCAN ",0)!=0','(s.rfind("INVSCAN ",0)!=0&&s.rfind("NATIVEINVPUT ",0)!=0)')
edit(bridge,'''        if(stop||!current_self||current_self!=current_host)return 0;
        inv_scan=std::move(s);return 1;''',
    '''        if(stop||!current_self)return 0;
        if(s.rfind("NATIVEINVPUT ",0)==0){native_inv_scan=std::move(s);return 1;}
        if(current_self!=current_host)return 0;
        inv_scan=std::move(s);return 1;''')
edit(hook,'#include "cst_player_equipment.hpp"','#include "cst_player_equipment.hpp"\n#include "inventory_item.h"\n#include "cst_native_inventory.hpp"')
edit(hook,'    void configure_appearance(CActor& actor){',
    '''    std::chrono::steady_clock::time_point next_native_inventory{};
    void native_inventory_frame(CActor& actor,const char* map,uint64_t incarnation,
            std::chrono::steady_clock::time_point now){
        if(!inv_scan_submit||!world_role||!world_role()||!actor.g_Alive()||!incarnation||
           now<next_native_inventory)return;
        next_native_inventory=now+std::chrono::seconds(1);
        cst_native_inventory::Snapshot scan;
        scan.native=actor.ID();scan.incarnation=incarnation;scan.map=map;
        const auto& all=actor.inventory().m_all;
        scan.total=static_cast<unsigned>(std::min<std::size_t>(all.size(),65535));
        scan.complete=all.size()<=cst_native_inventory::limit;
        for(auto* item:all){
            if(scan.items.size()>=cst_native_inventory::limit){scan.complete=false;break;}
            if(!item){scan.complete=false;continue;}
            const auto& object=item->object();
            const auto section=object.cNameSect();
            const auto condition=item->GetCondition();
            if(object.H_Parent()!=&actor||object.getDestroy()||object.ID()==u16(-1)||
               !section.c_str()||!std::isfinite(condition)||condition<0.f||condition>1.f){
                scan.complete=false;continue;
            }
            cst_native_inventory::Item row{section.c_str(),cst_equipment::quantize(condition),
                item->CurrPlace(),item->CurrSlot()};
            if(!cst_native_inventory::valid(row)||object.ID()==scan.native||
                !scan.items.emplace(object.ID(),std::move(row)).second)scan.complete=false;
        }
        if(!cst_native_inventory::valid(scan))return;
        std::ostringstream wire;wire<<"NATIVEINVPUT ";cst_native_inventory::write(wire,scan);
        inv_scan_submit(wire.str().c_str());
    }
    void configure_appearance(CActor& actor){''')
edit(hook,'actor->get_money(),observe_grounding(*actor),observe_player_look(*actor)}).c_str());',
    '''actor->get_money(),observe_grounding(*actor),observe_player_look(*actor)}).c_str());
            native_inventory_frame(*actor,map.c_str(),incarnation,now);''')
# Extend the existing bounded presentation stream with additional observed
# conditions. No network packet can apply health or status changes.
edit(hook,'    static cst_equipment::Look observe_player_look(CActor& actor){',
    '''    static cst_equipment::Effects observe_player_effects(CActor& actor){
        auto& condition=actor.conditions();
        const float psy=condition.GetPsyHealth(),satiety=condition.GetSatiety(),
            max_power=condition.GetMaxPower();
        if(!std::isfinite(psy)||!std::isfinite(satiety)||!std::isfinite(max_power))return {};
        return {true,cst_equipment::quantize(psy),cst_equipment::quantize(satiety),
            cst_equipment::quantize(max_power)};
    }
    static cst_equipment::Look observe_player_look(CActor& actor){''')
edit(hook,'actor->get_money(),observe_grounding(*actor),observe_player_look(*actor)}).c_str());',
    'actor->get_money(),observe_grounding(*actor),observe_player_look(*actor),observe_player_effects(*actor)}).c_str());')
edit("src/cst_actor_registry.hpp",'#include "cst_native_inventory.hpp"',
    '#include "cst_native_inventory.hpp"\n#include "cst_player_equipment.hpp"')
edit("src/cst_actor_registry.hpp",'''        auto it=actors.find(connection);if(it!=actors.end())it->second.appearance=value;''',
    '''        auto it=actors.find(connection);
        cst_equipment::Presentation parsed;
        if(it!=actors.end()&&cst_equipment::parse_presentation(value,parsed)&&
           (!parsed.actor.present||it->second.alive||!parsed.actor.health))
            it->second.appearance=value;''')
edit("src/cst_actor_registry.hpp",'    std::string inventory_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{',
    '''    std::string state_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{
        const auto* self=current(requester,now);
        const auto* peer=current(target,now);
        if(!self||!peer||self->map!=peer->map)return "ERR native_state_unavailable";
        cst_equipment::Presentation parsed;
        if(!cst_equipment::parse_presentation(peer->appearance,parsed)||!parsed.actor.present)
            return "ERR native_state_unavailable";
        // Return a canonical observation, not an instruction to restore it.
        std::ostringstream s;s<<"NATIVESTATE 1 "<<peer->connection<<' '<<peer->participant
            <<' '<<peer->binding<<' '<<peer->incarnation<<' '<<peer->map<<' '<<peer->alive
            <<' '<<cst_equipment::actor_presentation("-","-",parsed.actor);
        return s.str();
    }
    std::string inventory_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{''')
edit("src/cst_actor_registry.hpp",'now-i->second.at>std::chrono::seconds(3)?nullptr:&i->second;',
    'now<i->second.at||now-i->second.at>std::chrono::seconds(3)?nullptr:&i->second;')
edit("src/server.cpp",'    if(op=="NATIVEINVPUT")',
    '''    if(op=="NATIVESTATEREAD"){
        unsigned target=0;
        if(!(in>>target)||!target||!end(in))return "ERR native_state_request";
        return world.actor_registry.state_view(id,target);
    }
    if(op=="NATIVEINVPUT")''')
edit(hook,'            native_focus_status+=" | Stamina "+std::to_string((state.power+5)/10)+"%";',
    '''            native_focus_status+=" | Stamina "+std::to_string((state.power+5)/10)+"%";
            if(state.effects.present)
                native_focus_status+=" | Psy "+std::to_string((state.effects.psy+5)/10)+"%";''')
# Record actual active item and equipped outfit from the original
# inventory. The optional references must resolve inside this same
# snapshot; a truncated scan cannot claim that a missing row is empty.
edit(hook,'        if(!cst_native_inventory::valid(scan))return;',
    '''        const auto* active=actor.inventory().ActiveItem();
        const auto* outfit=actor.inventory().ItemFromSlot(OUTFIT_SLOT);
        const auto active_id=active?unsigned(active->object().ID()):65535u;
        const auto outfit_id=outfit?unsigned(outfit->object().ID()):65535u;
        if((!active||(active_id<65535&&scan.items.count(active_id)))&&
           (!outfit||(outfit_id<65535&&scan.items.count(outfit_id)))){
            scan.equipment_observed=true;
            scan.active=active_id;scan.outfit=outfit_id;
        }
        if(!cst_native_inventory::valid(scan))return;''')
# Per-participant durable observations. Restrict archive read/write to a
# named campaign with an authenticated connection; names alone are not IDs.
copyfile("ci/cst_character_archive.hpp","src/cst_character_archive.hpp")
edit("src/server.cpp",'#include "cst_player_equipment.hpp"',
    '#include "cst_player_equipment.hpp"\n#include "cst_character_archive.hpp"')
edit("src/server.cpp",'    cst_actor_registry::Registry actor_registry;',
    '    cst_actor_registry::Registry actor_registry;\n    cst_character_archive::Archive<cst_persist::Disk> characters;')
edit("src/cst_actor_registry.hpp",'    std::string state_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{',
    '''    const cst_native_inventory::Record* inventory_record(unsigned connection,Clock::time_point now=Clock::now())const{
        const auto* actor=current(connection,now);
        return actor&&actor->alive?inventory_.current(connection,actor->binding,now):nullptr;
    }
    std::string state_view(unsigned requester,unsigned target,Clock::time_point now=Clock::now())const{''')
edit("src/server.cpp",'    if(op=="NATIVEINVPUT")return world.actor_registry.inventory_submit(id,in);',
    '''    if(op=="CHARACTERREAD"&&end(in)){
        if(!world.campaign.enabled()||!world.disk.enabled||!world.players.count(id)||
           !cst_access.authenticated(id,world.players.at(id).name))return "ERR character_archive_auth";
        try{
            return world.characters.view(world.disk,world.campaign.meta(),world.campaign.player(id),
                world.checkpoint.revision,world.checkpoint.published.size(),world.checkpoint.published_checksum());
        }catch(...){return "ERR character_archive_corrupt";}
    }
    if(op=="NATIVEINVPUT"){
        auto reply=world.actor_registry.inventory_submit(id,in);
        if(reply!="OK NATIVEINV"||!world.campaign.enabled()||!world.disk.enabled||
           world.disk.fault||world.checkpoint.published.empty()||!world.checkpoint.revision||
           !world.players.count(id))return reply;
        const auto& player=world.players.at(id);
        if(!cst_access.authenticated(id,player.name))return reply;
        const auto now=cst_actor_registry::Clock::now();
        const auto* actor=world.actor_registry.current(id,now);
        const auto* inventory=world.actor_registry.inventory_record(id,now);
        if(!actor||!inventory||!actor->alive||!actor->participant||
           actor->participant!=world.campaign.player(id)||actor->map!=player.level)return reply;
        cst_character_archive::Record record;
        record.campaign=world.campaign.meta().campaign;
        record.name=cst_catalog::canonical(player.name);record.participant=actor->participant;
        record.checkpoint=world.checkpoint.revision;
        record.checkpoint_size=world.checkpoint.published.size();
        record.checkpoint_sum=world.checkpoint.published_checksum();
        record.x=player.x;record.y=player.y;record.z=player.z;
        record.presentation=actor->appearance;record.inventory=inventory->snapshot;
        if(!cst_character_archive::valid(record))return reply;
        try{
            const auto saved=world.characters.capture(world.disk,world.campaign.meta(),std::move(record));
            if(saved.rfind("ERR ",0)==0)return saved;
        }catch(...){return "ERR character_archive_corrupt";}
        return reply;
    }''')
# Automatic campaign readiness report; never dispatch native quest rewards,
# script callbacks or forced transitions from received observations.
edit(hook,'        if(progress.available&&!progress.host_complete)quest_notice+=" (partial)";',
    '''        if(progress.available&&!progress.host_complete)quest_notice+=" (partial)";
        quest_notice+=" | "+cst_quest::campaign_notice(cst_quest::campaign(v));''')
edit("src/server.cpp",'    if(op=="STORYREAD" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());',
    '''    if(op=="CAMPAIGNPROGRESS"&&end(in)){
        cst_story::Snapshot snapshot;
        if(!cst_story::parse(world.story.view(world.host,(unsigned)world.players.size()),snapshot))
            return "ERR campaign_progress";
        const auto report=cst_quest::campaign(snapshot);
        return "CAMPAIGNPROGRESS 1 "+std::to_string(snapshot.revision)+" "+
            std::to_string(report.available)+" "+std::to_string(report.total)+" "+
            std::to_string(report.aligned)+" "+std::to_string(report.different)+" "+
            std::to_string(report.waiting)+" "+std::to_string(report.ready);
    }
    if(op=="STORYREAD" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());''')
edit("src/server.cpp",'#include "cst_story.hpp"','#include "cst_story.hpp"\n#include "cst_quest_progress.hpp"')
# The 0.24.0 overlay replaces both historical network files. Install the
# merged current implementation and its regression fixture last.
copyfile("ci/cst_netopt.hpp","src/cst_netopt.hpp")
copyfile("ci/netopt_test.cpp","tests/netopt_test.cpp")
# Version 2 snapshot splicing is negotiated per connection. NETCAPS 1
# remains byte-for-byte compatible; never cache mutation or pose commands.
edit("src/server.cpp",'        bool negotiated=false;',
    '        bool negotiated=false,delta_negotiated=false;')
edit("src/server.cpp",'}else if(id&&line=="NETCAPS"){',
    '}else if(id&&(line=="NETCAPS"||line=="NETCAPS2")){')
edit("src/server.cpp",'cache.clear();negotiated=true;reply="NETCAPS 1";',
    'cache.clear();negotiated=true;delta_negotiated=line=="NETCAPS2";reply=delta_negotiated?"NETCAPS 2":"NETCAPS 1";')
edit("src/server.cpp",'cache.encode(index,process(id,cmd))',
    'cache.encode(index,process(id,cmd),delta_negotiated)')
edit(bridge,'thread_local bool net_negotiated=false;',
    'thread_local bool net_negotiated=false,net_delta=false;')
edit(bridge,'net_cache.clear();net_negotiated=false;net_active=false;',
    'net_cache.clear();net_negotiated=false;net_delta=false;net_active=false;')
edit(bridge,'''            if(!exchange(s.fd,"NETCAPS",reply)){report("ERROR network capabilities");return;}
            net_negotiated=reply=="NETCAPS 1";net_active=net_negotiated;''',
    '''            if(!exchange(s.fd,"NETCAPS2",reply)){report("ERROR network capabilities");return;}
            net_delta=reply=="NETCAPS 2";
            if(!net_delta&&!exchange(s.fd,"NETCAPS",reply)){report("ERROR network capabilities");return;}
            net_negotiated=net_delta||reply=="NETCAPS 1";net_active=net_negotiated;''')
edit(bridge,'''        const bool same=reply=="NETSAME";
        if(!net_cache.decode(index,reply))return false; // never invent a baseline
        if(same){
            net_hits.fetch_add(1,std::memory_order_relaxed);
            if(reply.size()>7)net_saved.fetch_add(reply.size()-7,std::memory_order_relaxed);
        }''',
    '''        const bool same=reply=="NETSAME";
        const bool delta=reply.rfind("NETDELTA ",0)==0;
        const auto received=reply.size();
        if(!net_cache.decode(index,reply,net_delta))return false; // never invent a baseline
        if(same||delta){
            net_hits.fetch_add(1,std::memory_order_relaxed);
            if(reply.size()>received)net_saved.fetch_add(reply.size()-received,std::memory_order_relaxed);
        }''')
# Personal inventory is a read-only observation. Suppress only exact
# repeats acknowledged by this connection; keep a two-second heartbeat
# below the server's four-second observation TTL.
edit(bridge,'        bool replica_stream=false,appearance_stream=false;',
    '        cst_netopt::InventoryPacer inventory_pacer;\n        bool replica_stream=false,appearance_stream=false;')
edit(bridge,'''            if(!personal_scan.empty()){
                if(!exchange(s.fd,personal_scan,reply)){report("ERROR native inventory exchange");return;}
            }''',
    '''            if(!personal_scan.empty()&&(!net_negotiated||
                    inventory_pacer.due(personal_scan,Clock::now()))){
                if(!exchange(s.fd,personal_scan,reply)){report("ERROR native inventory exchange");return;}
                inventory_pacer.acknowledge(personal_scan,reply,Clock::now());
            }''')
# Stabilization: the personal snapshot belongs to the pose just accepted
# by the bridge mailbox, never an old incarnation without a queued pose.
edit(hook,'            if(incarnation)tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,current_outfit,',
    '            if(incarnation&&tick(map.c_str(),p.x,p.y,p.z,std::atan2(d.x,d.z),motion,current_outfit,')
edit(hook,'''observe_player_effects(*actor)}).c_str());
            native_inventory_frame(*actor,map.c_str(),incarnation,now);''',
    '''observe_player_effects(*actor)}).c_str()))
                native_inventory_frame(*actor,map.c_str(),incarnation,now);''')
edit(hook,'inv_enabled=false; next_inv_scan={};',
    'inv_enabled=false; next_inv_scan={}; next_native_inventory={};')
# The worker must discard acknowledgements across inventory reset, and
# not transmit a personal scan removed from the previous generation.
edit(bridge,'        cst_netopt::InventoryPacer inventory_pacer;',
    '        cst_netopt::InventoryPacer inventory_pacer;\n        uint64_t paced_inventory_generation=0;')
edit(bridge,'''            if(!personal_scan.empty()&&(!net_negotiated||
                    inventory_pacer.due(personal_scan,Clock::now()))){''',
    '''            {
                std::lock_guard<std::mutex> l(data);
                if(paced_inventory_generation!=inv_generation){
                    inventory_pacer.clear();paced_inventory_generation=inv_generation;
                }
                if(inventory_generation!=inv_generation)personal_scan.clear();
            }
            if(!personal_scan.empty()&&(!net_negotiated||
                    inventory_pacer.due(personal_scan,Clock::now()))){''')
# Native Architecture Refinement source milestone. Maintain the existing
# distribution version until source generation and packaging can be checked.
edit(hook,'    std::map<unsigned,std::chrono::steady_clock::time_point> native_retry;',
    '''    cst_native_player::RetryBook native_retry;
    const CLevel* native_scope_level=nullptr;
    const xrServer* native_scope_server=nullptr;''')
edit(hook,'native_players.clear();retire_native_players();native_retry.clear();',
    '''native_players.clear();retire_native_players();native_retry.clear();
        cst_native_player::recognition.clear();
        native_scope_level=nullptr;native_scope_server=nullptr;''')
edit(hook,'''        auto& next=native_retry[p.id];
        if(now<next)return false;
        next=now+std::chrono::seconds(1);''',
    '        if(!native_retry.allow(key,now))return false;')
edit(hook,'''        if(native_mode){
            for(int i=0;i<count;++i)desired.push_back({peers[i].id,peers[i].binding,peers[i].incarnation});''',
    '''        if(native_mode){
            if(native_scope_level!=&level||native_scope_server!=level.Server){
                reset_native_players();
                native_scope_level=&level;native_scope_server=level.Server;
            }
            for(int i=0;i<count;++i)desired.push_back({peers[i].id,peers[i].binding,peers[i].incarnation});''')
edit(hook,'''            for(auto it=native_retry.begin();it!=native_retry.end();){
                const bool present=std::any_of(desired.begin(),desired.end(),[&](const auto& p){return p.connection==it->first;});
                if(!present)it=native_retry.erase(it);else ++it;
            }''',
    '            if(!count)desired.clear();\n            native_retry.prune(desired);')
# Apply the existing local movement constraint to native bodies even when
# a fallback visual could not be allocated. No change to native physics.
edit(hook,'        bool obstacle=false;Fvector obstacle_feet;float earliest=1.f;',
    '''        bool obstacle=false;Fvector obstacle_feet;float earliest=1.f;
        if(g_pGameLevel){
            for(const auto& item:native_players.entries()){
                const auto& entry=item.second;const auto& handle=entry.handle;
                if(handle.id==cst_native_player::no_object)continue;
                auto* native=cst_native_factory::find(Level(),static_cast<u16>(handle.id),handle.instance,handle.ticket);
                Fvector feet;unsigned motion;float t=1.f;
                if(!native||!native->matches_peer(entry.peer)||!native->body_pose(feet,motion))continue;
                if(cst_presence::clip(presence_vec(from),presence_vec(to),presence_vec(feet),h,motion,.62f,t)&&t<earliest){
                    earliest=t;obstacle=true;obstacle_feet=feet;
                }
            }
        }''')
edit(hook,'''            Fvector feet;feet.set(p.x,p.y,p.z);unsigned motion=p.motion;
            if(item.second->native_render){
                auto* native=native_body_for(p);
                if(native)native->body_pose(feet,motion);
            }''',
    '''            // A native body is already considered above. Never count
            // the suppressed visual's stale pose as another participant.
            if(item.second->native_render||native_body_for(p))continue;
            Fvector feet;feet.set(p.x,p.y,p.z);unsigned motion=p.motion;''')
# NPC Behavior source milestone: diagnose actual locomotion agreement
# only for confirmed NPC pairs. The idle guard is in the binding helper.
edit(hook,'                npc_hud+=" | host AI leases";',
    '                npc_hud+=" | host AI leases"+npc_bindings.behavior().text();')
# Inventory & Interaction: expose observational changes only to the
# owning live actor. A consumed door confirmation cannot apply twice.
edit(hook,'live.id==here.id&&door_confirmations.allows(live,host))',
    'live.id==here.id&&door_confirmations.consume(live,host,now))')
edit("src/server.cpp",'    if(op=="NATIVEINVREAD"){',
    '''    if(op=="NATIVEINVCHANGES"&&end(in)){
        const auto* row=world.actor_registry.inventory_record(id);
        if(!row)return "ERR native_inventory_unavailable";
        const auto& c=row->changes;
        return "NATIVEINVCHANGES 1 "+std::to_string(row->binding)+" "+
            std::to_string(row->revision)+" "+std::to_string(c.known)+" "+
            std::to_string(c.added)+" "+std::to_string(c.removed)+" "+
            std::to_string(c.replaced)+" "+std::to_string(c.relocated)+" "+
            std::to_string(c.condition_changed)+" "+std::to_string(c.equipment_known)+" "+
            std::to_string(c.active_changed)+" "+std::to_string(c.outfit_changed);
    }
    if(op=="NATIVEINVREAD"){''')
# Campaign Integration source milestone: capture one fresh host journal
# alongside a successfully committed checkpoint. Observational metadata is
# deliberately separate from native save publication and never replays flags.
copyfile("ci/cst_campaign_recovery.hpp","src/cst_campaign_recovery.hpp")
edit("src/server.cpp",'#include "cst_quest_progress.hpp"',
    '#include "cst_quest_progress.hpp"\n#include "cst_campaign_recovery.hpp"')
edit("src/server.cpp",'    cst_character_archive::Archive<cst_persist::Disk> characters;',
    '''    cst_character_archive::Archive<cst_persist::Disk> characters;
    cst_campaign_recovery::Archive<cst_persist::Disk> campaign_recovery;
    std::string campaign_capture_status="NOT_ATTEMPTED";''')
edit("src/server.cpp",'    if(op=="CHECKPOINT") return world.checkpoint.process(id,world.host,in);',
    '''    if(op=="CHECKPOINT"){
        const auto reply=world.checkpoint.process(id,world.host,in);
        if(reply=="OK COMMIT"&&world.campaign.enabled()&&world.disk.enabled&&
           id==world.host&&world.players.count(id)){
            const auto now=cst_story::Clock::now();
            world.story.sweep(now);
            const auto member=world.story.members.find(id);
            world.campaign_capture_status="WAITING";
            if(member!=world.story.members.end()){
                try{
                    const auto result=world.campaign_recovery.capture(world.disk,world.campaign.meta(),
                        world.checkpoint.revision,world.checkpoint.published.size(),
                        world.checkpoint.published_checksum(),member->second,world.players.at(id).level,now);
                    world.campaign_capture_status=result=="OK STORYARCHIVE saved"?"SAVED":
                        result=="OK STORYARCHIVE unchanged"?"UNCHANGED":
                        result=="ERR story_archive_wait"?"WAITING":"ERROR";
                }catch(...){world.campaign_capture_status="ERROR";}
            }
        }
        // Never report a failed native save when only optional metadata failed.
        return reply;
    }
    if(op=="CAMPAIGNRECOVERY"&&end(in)){
        if(!world.campaign.enabled()||!world.disk.enabled||!world.campaign.player(id)||
           !world.players.count(id))return "ERR no_campaign";
        const auto now=cst_story::Clock::now();world.story.sweep(now);
        const auto member=world.story.members.find(id);
        try{
            return world.campaign_recovery.status(world.disk,world.campaign.meta(),
                world.checkpoint.revision,world.checkpoint.published.size(),
                world.checkpoint.published_checksum(),
                member==world.story.members.end()?nullptr:&member->second,
                world.players.at(id).level,now)+" "+world.campaign_capture_status;
        }catch(...){return "ERR story_archive_corrupt";}
    }''')
# 0.74.2: single movement owner for confirmed ordinary human NPCs.
# Keep all identity, script, graph, accessibility and player clearance gates.
# Do not repeatedly ForceTransform a human when its native route rejects
# the goal: defer and report rather than fighting the engine planner.
edit(hook,'            const bool idle=cst_exp::idle_lease(local,host);',
    '''            // Managed human movement is applied only after the two-snapshot binding.
            if(native_npc&&host.kind=="npc")continue;
            const bool idle=cst_exp::idle_lease(local,host);''')
edit(root/"CustomMonster.h",
    '    bool cst_host_idle(bool managed=false);\n    void cst_clear_idle(){cst_idle_until=0;cst_idle_epoch=0;}',
    '    bool cst_host_idle(bool managed=false,bool parked=false);\n    bool cst_rest_parked() const;\n    void cst_clear_idle(){cst_idle_until=0;cst_idle_epoch=0;cst_idle_parked=false;}')
edit(root/"CustomMonster.h",'    u64 cst_idle_epoch=0;',
    '    u64 cst_idle_epoch=0;\n    bool cst_idle_parked=false;')
edit(root/"CustomMonster.cpp",'bool CCustomMonster::cst_host_idle(bool managed){',
    'bool CCustomMonster::cst_host_idle(bool managed,bool parked){')
edit(root/"CustomMonster.cpp",
    '        (cst_idle_epoch&&(!cst_can_follow()||std::abs(movement().speed())>.15f)) ||',
    '''        (cst_idle_epoch&&(!cst_can_follow()||std::abs(movement().speed())>.15f)) ||
        (cst_idle_parked&&!movement().cst_follow_active()) ||''')
edit(root/"CustomMonster.cpp",'''    if(managed)movement().cst_cancel_follow();
    cst_idle_epoch=managed?cst_ai_authority::current():0;
    cst_idle_until=Device.dwTimeGlobal+1250;''',
    '''    if(parked&&(!managed||!movement().cst_follow_active()))return false;
    if(managed&&!parked)movement().cst_cancel_follow();
    // A parked human keeps its validated host destination while the
    // stationary lease suppresses local thinking; do not restore a stale
    // local route merely because the guest reached the host's location.
    cst_idle_parked=parked;
    cst_idle_epoch=managed?cst_ai_authority::current():0;
    cst_idle_until=Device.dwTimeGlobal+(parked?cst_ai_authority::hold_lease_ms:1250);''')
edit(root/"cst_npc_follow.inc",'''    m_cst_until = Device.dwTimeGlobal + 1500;
    level_path().set_dest_vertex(vertex);''',
    '''    m_cst_until = Device.dwTimeGlobal + cst_ai_authority::route_lease_ms;
    // A repeated host sample renews the lease without rebuilding the path.
    if(cst_ai_authority::destination_changed(level_dest_vertex_id(),vertex))
        level_path().set_dest_vertex(vertex);''')
edit(hook,'        unsigned routed=0, outside=0, close=0;',
    '        unsigned routed=0, outside=0, close=0, managed_routed=0, managed_parked=0, managed_deferred=0;')
# The previous managed hold is retained for mutants only. Ordinary
# humans must pass through the route-preserving parked branch below.
edit(hook,'if(confirmed.stationary.count(match.host_id)&&cst_npc_binding::position_aligned(here,host)&&cst_exp::idle_lease(here,host)&&npc->cst_host_idle(true)){',
    'if(host.kind!="npc"&&confirmed.stationary.count(match.host_id)&&cst_npc_binding::position_aligned(here,host)&&cst_exp::idle_lease(here,host)&&npc->cst_host_idle(true)){')
edit(root/"CustomMonster.h",'    void cst_release_idle(){cst_idle_until=0;}',
    '    void cst_release_idle(){cst_clear_idle();}')
edit(hook,'            cst_native::Step step;',
    '''            // One native path owns human locomotion, including at the
            // old distance deadband. Protected or unavailable goals defer;
            // no forced position transform is used for ordinary humans.
            if(host.kind=="npc"){
                Fvector goal;goal.set(host.x,host.y,host.z);
                if(cst_npc_binding::managed_route(here,host)&&ai().get_level_graph()&&
                    goal.distance_to_sqr(actor.Position())>2.25f){
                    const auto& graph=ai().level_graph();
                    const auto vertex=graph.vertex_id(goal);
                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,goal)&&
                        npc->movement().cst_follow(vertex)){
                        ++routed;++managed_routed;
                        const bool parked=confirmed.stationary.count(match.host_id)&&
                            cst_npc_binding::position_aligned(here,host)&&
                            cst_exp::idle_lease(here,host)&&npc->cst_host_idle(true,true);
                        if(parked){++npc_idle_applied;++managed_parked;}
                        if(parked||host.detail.speed>.15f)
                            npc->cst_apply_pose(host.detail.yaw,
                                host.detail.locomotion?host.detail.stance:0,
                                host.detail.locomotion?host.detail.gait:0,parked);
                        continue;
                    }
                }
                if(cst_npc_binding::position_aligned(here,host))++close;else ++outside;
                ++managed_deferred;continue;
            }
            cst_native::Step step;''')
edit(hook,'matched=%u corrected=%u skipped=%u routed=%u close=%u outside=%u',
    'matched=%u corrected=%u skipped=%u routed=%u close=%u outside=%u human_routes=%u parked=%u deferred=%u')
edit(hook,'native_matched,native_applied,native_skipped,routed,close,outside);',
    'native_matched,native_applied,native_skipped,routed,close,outside,managed_routed,managed_parked,managed_deferred);')
# 0.74.3: render-only ground item replication from existing host census.
# No gameplay objects are spawned: pickup and transfer remain separate.
for folder in (Path("src"),root):
    copyfile("ci/cst_world_items.hpp",folder/"cst_world_items.hpp")
copyfile("ci/cst_ground_preview.inc",root/"cst_ground_preview.inc")
copyfile("ci/world_items_test.cpp","tests/world_items_test.cpp")
edit(hook,'#include "cst_dynamic_world.hpp"',
    '#include "cst_dynamic_world.hpp"\n#include "cst_world_items.hpp"')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_world_items_test tests/world_items_test.cpp)\nadd_test(NAME world_items_preview COMMAND cst_world_items_test)\n")
# 0.74.4: independently sampled host objective completion.
# A bridge read returns the journal and its local receive serial under
# one mutex; repeated reads of a cache are not independent confirmation.
edit("src/bridge.h",
    'CST_API int cst_story_read(char* output,unsigned capacity);',
    'CST_API int cst_story_read(char* output,unsigned capacity);\nCST_API int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample);')
edit(bridge,'Clock::time_point story_received{};',
    'Clock::time_point story_received{};\nuint64_t story_sample_serial=0;')
edit(bridge,'if(valid&&story.host==current_host){story_snapshot=reply;story_received=Clock::now();}',
    'if(valid&&story.host==current_host){story_snapshot=reply;story_received=Clock::now();++story_sample_serial;}')
with bridge.open("a",encoding="utf-8") as f:
    f.write("""
int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample){
    try{
        std::lock_guard<std::mutex> l(data);
        if(!output||!capacity||!sample)return -1;
        *sample=0;output[0]=0;
        if(stop||!current_self||!current_host||story_snapshot.empty()||
           Clock::now()-story_received>milliseconds(1200)||!story_sample_serial)return 0;
        const int result=copy_world(story_snapshot,output,capacity);
        if(result>0)*sample=story_sample_serial;
        return result;
    }catch(...){return -1;}
}
""")
edit(hook,'    Status story_read=nullptr,story_status=nullptr;',
    '    Status story_read=nullptr,story_status=nullptr;\n    using QuestRead=int (*)(char*,unsigned,uint64_t*);\n    QuestRead story_fresh_read=nullptr;')
edit(hook,'story_mark=nullptr;story_read=nullptr;story_status=nullptr;',
    'story_mark=nullptr;story_read=nullptr;story_status=nullptr;story_fresh_read=nullptr;')
edit(hook,'        story_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_read"));',
    '        story_read=reinterpret_cast<Status>(GetProcAddress(module,"cst_story_read"));\n        story_fresh_read=reinterpret_cast<QuestRead>(GetProcAddress(module,"cst_story_fresh_read"));')
edit(hook,'        if(story_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!cst_story::parse(buf.data(),v)||!v.host){',
    '''        uint64_t quest_sample=0;
        const auto capacity=static_cast<unsigned>(buf.size());
        const int read_result=story_fresh_read?
            story_fresh_read(buf.data(),capacity,&quest_sample):story_read(buf.data(),capacity);
        if(read_result<=0||!cst_story::parse(buf.data(),v)||!v.host){''')
edit(hook,'cst_quest_execution::gate.publish(v,map);',
    '{if(quest_sample)cst_quest_execution::gate.publish(v,map,now,quest_sample);\n            else cst_quest_execution::gate.clear();}')
edit(hook,'story_hud+=" | Native quest coordination ON";',
    'story_hud+=" | Shared quest execution ON";')
# Apply only already existing child objectives with a purely declarative
# positive-info condition and no objective-specific action. The regular
# manager completes them, removes markers, updates PDA and issues its
# ordinary state-change notification once. No task or info is created.
edit(manager,'                ETaskState const state = obj.UpdateState();',
    '''                ETaskState state = obj.UpdateState();
                bool cst_remote_completion=false;
                if(state==eTaskStateInProgress&&i!=ROOT_TASK_OBJECTIVE&&
                   t->GetTaskType()==eTaskTypeStoryline&&
                   !obj.m_completeInfos.empty()&&obj.m_failInfos.empty()&&
                   obj.m_complete_lua_functions.empty()&&obj.m_fail_lua_functions.empty()&&
                   obj.m_lua_functions_on_complete.empty()&&obj.m_lua_functions_on_fail.empty()&&
                   obj.m_infos_on_complete.empty()&&obj.m_infos_on_fail.empty()&&
                   !obj.m_pScriptHelper.not_empty()){
                    std::vector<std::string> required;
                    bool valid=true;
                    for(const auto& flag:obj.m_completeInfos){
                        const char* key=flag.c_str();
                        if(!key||!cst_story::token(key)){valid=false;break;}
                        required.emplace_back(key);
                    }
                    if(valid&&cst_quest_execution::gate.completed(
                        Level().name().c_str()?Level().name().c_str():"",
                        t->m_ID.c_str()?t->m_ID.c_str():"",
                        static_cast<unsigned>(t->GetTaskType()),static_cast<unsigned>(objectives),
                        static_cast<unsigned>(i),required)){
                        state=eTaskStateCompleted;cst_remote_completion=true;
                    }
                }''')
edit(manager,'''                if ((state == eTaskStateFail) || (state == eTaskStateCompleted))
                    SetTaskState(t, state, i);''',
    '''                if ((state == eTaskStateFail) || (state == eTaskStateCompleted)){
                    if(cst_remote_completion)
                        Msg("[CST quest] Confirmed host objective %s:%u",t->m_ID.c_str(),unsigned(i));
                    SetTaskState(t, state, i);
                }''')
# 0.74.5: keep journal observation available even when the stricter
# quest transport is temporarily stale. The fallback cannot grant remote
# completion or refresh an expired proof.
edit(hook,'''        const int read_result=story_fresh_read?
            story_fresh_read(buf.data(),capacity,&quest_sample):story_read(buf.data(),capacity);''',
    '''        int read_result=story_fresh_read?
            story_fresh_read(buf.data(),capacity,&quest_sample):0;
        if(read_result<=0){
            quest_sample=0;
            cst_quest_execution::gate.clear();
            read_result=story_read(buf.data(),capacity);
        }''')
# 0.74.6: do not rebuild native UI during a committed process handoff.
# Keep the existing profile locks, worker gate and normal engine quit.
core=Path("upstream/src/xrCore")
engine=Path("upstream/src/xrEngine")
menu=root/"ui/UIMMShniaga.cpp"
menu_header=root/"ui/UIMMShniaga.h"
copyfile("ci/cst_shutdown_trace.hpp",core/"cst_shutdown_trace.hpp")
copyfile("ci/cst_shutdown_trace.hpp","src/cst_shutdown_trace.hpp")
copyfile("ci/shutdown_trace_test.cpp","tests/shutdown_trace_test.cpp")
edit(menu_header,'    void CstPanelClose();',
    '    void CstPanelClose();\n    bool m_cst_shutdown_requested=false;\n    void CstPrepareShutdown();')
edit(menu,'#include "cst_native_panel.inc"',
    '#include "xrCore/cst_shutdown_trace.hpp"\n#include "cst_native_panel.inc"')
edit(menu,'    CstPoll();','    CstPoll();\n    if(m_cst_shutdown_requested)return;')
edit(menu,'    if(CstKey(dik,keyboard_action))return true;',
    '    if(m_cst_shutdown_requested)return true;\n    if(CstKey(dik,keyboard_action))return true;')
edit(menu,'void CUIMMShniaga::OnBtnClick()\n{',
    'void CUIMMShniaga::OnBtnClick()\n{\n#ifdef _WIN32\n    if(m_cst_shutdown_requested)return;\n#endif')
edit(menu,'bool CUIMMShniaga::OnMouseAction(float x, float y, EUIMessages mouse_action)\n{',
    'bool CUIMMShniaga::OnMouseAction(float x, float y, EUIMessages mouse_action)\n{\n#ifdef _WIN32\n    if(m_cst_shutdown_requested)return true;\n#endif')
# Record shutdown boundaries outside the engine's logging system.
application=engine/"x_ray.cpp"
edit(application,'#include "x_ray.h"','#include "x_ray.h"\n#include "xrCore/cst_shutdown_trace.hpp"')
edit(application,'    FrameMarkStart(FRAME_MARK_APPLICATION_SHUTDOWN);',
    '    cst_shutdown::write("CApplication destructor begin");\n    FrameMarkStart(FRAME_MARK_APPLICATION_SHUTDOWN);')
for phase,statement in (
    ("persistent OnAppEnd begin","    if (g_pGamePersistent)\n        g_pGamePersistent->OnAppEnd();"),
    ("persistent destruction begin","    if (m_game_module)\n        m_game_module->destroy_persistent(g_pGamePersistent);"),
    ("input settings cleanup begin","    xr_delete(pInput);"),
    ("console destruction begin","    destroyConsole();"),
    ("device cleanup begin","    Device.CleanupVideoModes();"),
    ("render destruction begin","    Device.Destroy();"),
    ("engine destruction begin","    Engine.Destroy();"),
    ("core destruction begin","    Core._destroy();"),
    ("debug finalization begin","    xrDebug::Finalize();"),
):
    edit(application,statement,'    cst_shutdown::write("'+phase+'");\n'+statement)
edit(application,'    {\n        ZoneScopedN("SDL_Quit");',
    '    cst_shutdown::write("SDL quit begin");\n    {\n        ZoneScopedN("SDL_Quit");')
edit(application,'    FrameMarkEnd(FRAME_MARK_APPLICATION_SHUTDOWN);',
    '    FrameMarkEnd(FRAME_MARK_APPLICATION_SHUTDOWN);\n    cst_shutdown::write("CApplication destructor body complete");')
edit(application,'    Device.Shutdown();','    cst_shutdown::write("device shutdown begin");\n    Device.Shutdown();\n    cst_shutdown::write("device shutdown complete");')
edit(core/"xrCore.cpp",'#include "xrCore.h"','#include "xrCore.h"\n#include "cst_shutdown_trace.hpp"')
edit(core/"xrCore.cpp",'        FS._destroy();','        cst_shutdown::write("filesystem destruction begin");\n        FS._destroy();')
edit(core/"xrCore.cpp",'        TaskScheduler = nullptr;',
    '        cst_shutdown::write("task scheduler destruction begin");\n        TaskScheduler = nullptr;\n        cst_shutdown::write("task scheduler destruction complete");')
edit(core/"xrCore.cpp",'        Memory._destroy();',
    '        cst_shutdown::write("shared memory destruction begin");\n        Memory._destroy();\n        cst_shutdown::write("shared memory destruction complete");')
# Preserve the actual Windows BugTrap terminate filter. The trace must
# run before it, independently of the already closed normal engine log.
debug=core/"xrDebug.cpp"
edit(debug,'#include "xrDebug.h"','#include "xrDebug.h"\n#include "cst_shutdown_trace.hpp"')
edit(debug,'    BT_SetTerminate();',
    '''    std::set_terminate(+[]{
        cst_shutdown::exception("C++ terminate before BugTrap");
        BT_CallCppFilter();
    });''')
edit(debug,'    GatherInfo(assertionInfo, sizeof(assertionInfo), loc, expr, desc, arg1, arg2);',
    '    cst_shutdown::write("xrDebug::Fail",desc);\n    GatherInfo(assertionInfo, sizeof(assertionInfo), loc, expr, desc, arg1, arg2);\n    cst_shutdown::write("xrDebug assertion",assertionInfo);')
edit(debug,'LONG WINAPI xrDebug::UnhandledFilter(EXCEPTION_POINTERS* exPtrs)\n{\n#if defined(XR_PLATFORM_WINDOWS)',
    '''LONG WINAPI xrDebug::UnhandledFilter(EXCEPTION_POINTERS* exPtrs)
{
#if defined(XR_PLATFORM_WINDOWS)
    if(exPtrs&&exPtrs->ExceptionRecord)
        cst_shutdown::structured_exception(exPtrs->ExceptionRecord->ExceptionCode);''')
# Distinguish successful body exit from member/static teardown.
entry=Path("upstream/src/xr_3da/entry_point.cpp")
edit(entry,'#include "xrEngine/x_ray.h"','#include "xrEngine/x_ray.h"\n#include "xrCore/cst_shutdown_trace.hpp"')
edit(entry,'''    CApplication app{ commandLine, game, s_render_modules };

    return app.Run();''',
    '''    int result=0;
    {
        CApplication app{ commandLine, game, s_render_modules };
        result=app.Run();
        cst_shutdown::write("application run returned");
    }
    cst_shutdown::write("application object destroyed");
    return result;''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nif(WIN32)\n    add_executable(cst_shutdown_trace_test tests/shutdown_trace_test.cpp)\nendif()\n")
# 0.74.7: SDL can terminate the run loop directly, bypassing the
# deferred KERNEL:disconnect. Finish any live level while UI, scripts,
# network, audio, renderer and the ALife owner are still alive.
persistent=engine/"IGame_Persistent.cpp"
edit(engine/"IGame_Persistent.h",'    virtual void OnAppEnd();',
    '    virtual void OnAppEnd();\n    void CstDisconnectForShutdown();')
edit(persistent,'#include "IGame_Persistent.h"',
    '#include "IGame_Persistent.h"\n#include "xrCore/cst_shutdown_trace.hpp"')
edit(persistent,'void IGame_Persistent::OnAppEnd()\n{',
    '''void IGame_Persistent::CstDisconnectForShutdown()
{
    if (!g_pGameLevel)
        return;
    cst_shutdown::write("active level shutdown begin");
    if (pInput)
        pInput->GrabInput(false);
    if (Console)
        Console->Hide();
    g_pGameLevel->net_Stop();
    cst_shutdown::write("active level net_Stop complete");
    DestroyLevel(g_pGameLevel);
    Disconnect();
    cst_shutdown::write("active level shutdown complete");
}

void IGame_Persistent::OnAppEnd()
{''')
edit(application,'    cst_shutdown::write("device shutdown begin");',
    '''    // No more frames: do not execute queued start/load events during exit.
    // The normal disconnect event may already have destroyed this level.
    if (g_pGamePersistent)
        g_pGamePersistent->CstDisconnectForShutdown();
    cst_shutdown::write("device shutdown begin");''')
# Build 80: trace font instances across render teardown. No engine logger
# is used here, since a surviving static owner may run after Core._destroy().
font_source=engine/"GameFont.cpp"
edit(font_source,'#include "GameFont.h"','#include "GameFont.h"\n#include "xrCore/cst_shutdown_trace.hpp"\n#include <cstdio>')
edit(font_source,'    pFontRender->Initialize(cShader, cTexture);',
    '''    pFontRender->Initialize(cShader, cTexture);
    char cst_font_detail[512]{};
    std::snprintf(cst_font_detail,sizeof(cst_font_detail),"font=%p render=%p shader=%.120s texture=%.200s",
        static_cast<void*>(this),static_cast<void*>(pFontRender),cShader,cTexture);
    cst_shutdown::write("font initialized",cst_font_detail);''')
edit(font_source,'    GEnv.RenderFactory->DestroyFontRender(pFontRender);',
    '''    char cst_font_detail[128]{};
    std::snprintf(cst_font_detail,sizeof(cst_font_detail),"font=%p render=%p",
        static_cast<void*>(this),static_cast<void*>(pFontRender));
    cst_shutdown::write("font destroy begin",cst_font_detail);
    GEnv.RenderFactory->DestroyFontRender(pFontRender);
    cst_shutdown::write("font destroy complete",cst_font_detail);''')
# Join task workers while the global scheduler and core facilities are
# still valid. Explicit Shutdown is idempotent; the destructor is the
# fallback for other owners of TaskManager.
task_header=core/"Threading/TaskManager.hpp"
task_source=core/"Threading/TaskManager.cpp"
edit(task_header,'    ~TaskManager();','    ~TaskManager();\n    void Shutdown();')
edit(task_source,'#include "TaskManager.hpp"','#include "TaskManager.hpp"\n#include "xrCore/cst_shutdown_trace.hpp"')
edit(task_source,'''TaskManager::~TaskManager()
{
    ZoneScoped;
    shouldStop.store(true, std::memory_order_release);''',
    '''TaskManager::~TaskManager()
{
    Shutdown();
}

void TaskManager::Shutdown()
{
    ZoneScoped;
    if (shouldStop.exchange(true, std::memory_order_acq_rel))
        return;
    cst_shutdown::write("task worker stop requested");''')
edit(task_source,'''    while (!workers.empty())
    {
        newWorkArrived.Set();
        Sleep(0);
    }
    for (auto& thread : workerThreads)''',
    '''    for (;;)
    {
        {
            std::lock_guard guard{ workersLock };
            if (workers.empty())
                break;
        }
        newWorkArrived.Set();
        Sleep(0);
    }
    for (auto& thread : workerThreads)''')
edit(task_source,'''        if (thread.joinable())
            thread.join();
    }
}

void TaskManager::RegisterThisThreadAsWorker()''',
    '''        if (thread.joinable())
            thread.join();
    }
    cst_shutdown::write("task workers joined");
}

void TaskManager::RegisterThisThreadAsWorker()''')
# Preserve the previous SDL logging sink instead of calling the X-Ray
# log callback from SDL_Quit or a late SDL worker after FS destruction.
core_source=core/"xrCore.cpp"
edit(core_source,'void SDLLogOutput(void* userdata, int category, SDL_LogPriority priority, const char* message);',
    '''void SDLLogOutput(void* userdata, int category, SDL_LogPriority priority, const char* message);
static SDL_LogOutputFunction cst_previous_sdl_log = nullptr;
static void* cst_previous_sdl_log_data = nullptr;''')
edit(core_source,'        SDL_LogSetOutputFunction(SDLLogOutput, nullptr);',
    '''        SDL_LogGetOutputFunction(&cst_previous_sdl_log, &cst_previous_sdl_log_data);
        SDL_LogSetOutputFunction(SDLLogOutput, nullptr);''')
edit(core_source,'''        cst_shutdown::write("task scheduler destruction begin");
        TaskScheduler = nullptr;
        cst_shutdown::write("task scheduler destruction complete");
''','')
edit(core_source,'        cst_shutdown::write("filesystem destruction begin");',
    '''        cst_shutdown::write("task scheduler destruction begin");
        if (TaskScheduler)
            TaskScheduler->Shutdown();
        TaskScheduler = nullptr;
        cst_shutdown::write("task scheduler destruction complete");
        SDL_LogSetOutputFunction(cst_previous_sdl_log, cst_previous_sdl_log_data);
        cst_shutdown::write("SDL log callback restored");
        cst_shutdown::write("filesystem destruction begin");''')
# If a distinct background worker still faults, identify its module and
# relative instruction offset without touching the faulting memory.
edit(debug,'        cst_shutdown::structured_exception(exPtrs->ExceptionRecord->ExceptionCode);',
    '''    {
        cst_shutdown::structured_exception(exPtrs->ExceptionRecord->ExceptionCode);
        cst_shutdown::exception_origin(exPtrs->ExceptionRecord->ExceptionAddress);
    }''')
# 0.74.9: ordinary NPC rest and guest dialogue leases.
# Keep the host's existing native dialog and story control authoritative.
edit("src/server.cpp",'        static cst_dialogue::State dialogue;',
    '        static cst_dialogue::State dialogue;\n        static cst_dialogue::GuestHold guest_hold;')
edit("src/server.cpp",'    if(op=="DIALOGUE"||op=="DIALOGUEREAD"){',
    '    if(op=="DIALOGUE"||op=="DIALOGUEREAD"||op=="DIALOGUEGUEST"){')
edit("src/server.cpp",'            return cst_dialogue::encode(dialogue.read(world.host,host->second.level));',
    '''            const auto own=dialogue.read(world.host,host->second.level);
            if(id==world.host){
                if(own.talk.active)return cst_dialogue::encode({});
                const auto requester=world.players.find(guest_hold.owner());
                if(requester==world.players.end()||requester->second.level!=host->second.level){
                    guest_hold.clear();return cst_dialogue::encode({});
                }
                return cst_dialogue::encode(guest_hold.read(world.host,host->second.level));
            }
            return cst_dialogue::encode(own);''')
edit("src/server.cpp",'        return dialogue.update(id,world.host,sample)?"OK DIALOGUE":"ERR dialogue_owner_or_revision";',
    '''        if(op=="DIALOGUEGUEST"){
            if(host==world.players.end()||host->second.level!=world.players.at(id).level)
                return "ERR dialogue_map";
            if(dialogue.read(world.host,host->second.level).talk.active&&sample.active)
                return "ERR dialogue_busy";
            return guest_hold.update(id,world.host,sample)?"OK DIALOGUE":"ERR dialogue_busy";
        }
        return dialogue.update(id,world.host,sample)?"OK DIALOGUE":"ERR dialogue_owner_or_revision";''')
edit(hook,'    std::string dialogue_notice="Dialogue: waiting";',
    '''    std::string dialogue_notice="Dialogue: waiting";
    cst_dialogue::Sample guest_dialogue_sent;
    cst_dialogue::Sample guest_dialogue_request(){
        cst_dialogue::Sample next;
        const auto talk=::cst_talk_sample();
        if(talk.active&&g_pGameLevel&&Actor()&&replica.owner&&replica.level==talk.map){
            auto* obj=Level().Objects.net_Find(static_cast<u16>(talk.npc));
            auto* npc=smart_cast<CCustomMonster*>(obj);
            if(npc&&!smart_cast<CActor*>(obj)&&npc->g_Alive()&&
                npc->Position().distance_to_sqr(Actor()->Position())<=25.f){
                const auto local=describe(*npc,talk.map.c_str());
                unsigned count=0;
                for(const auto& row:replica.records){
                    const auto& remote=row.second;
                    if(remote.kind!="npc"||!remote.alive||remote.detail.story||
                       !remote.detail.extended||!cst_exp::identity(local,remote)||
                       !cst_npc_binding::compatible_profile(local.detail.profile,remote.detail.profile))continue;
                    if(!row.first||row.first>65536||row.first!=remote.id)continue;
                    ++count;next.active=true;next.npc=row.first-1;next.map=talk.map;
                    next.target_name=remote.detail.name;next.target_section=remote.detail.section;
                }
                if(count!=1)next={};
            }
        }
        next.revision=guest_dialogue_sent.revision;
        if(next.active&&(!next.revision||!next.valid())){
            // Revision zero is not a valid active sample; check on a temporary revision.
            next.revision=1;
            if(!next.valid())next={};
            next.revision=guest_dialogue_sent.revision;
        }
        if(cst_dialogue::fields(next)!=cst_dialogue::fields(guest_dialogue_sent))
            ++next.revision;
        guest_dialogue_sent=next;return next;
    }
    bool guest_dialogue_hold(const cst_dialogue::Sample& request){
        if(!request.active||request.target_name=="-"||!g_pGameLevel||!Actor()||
           Actor()->IsTalking()||request.map!=Level().name().c_str())return false;
        auto* obj=Level().Objects.net_Find(static_cast<u16>(request.npc));
        auto* npc=smart_cast<CCustomMonster*>(obj);
        if(!npc||smart_cast<CActor*>(obj)||!npc->cst_can_follow())return false;
        const auto local=describe(*npc,request.map.c_str());
        if(local.kind!="npc"||!local.alive||local.detail.story||local.detail.flags||
            local.detail.name!=request.target_name||local.detail.section!=request.target_section||
            !ai().get_level_graph())return false;
        const auto& graph=ai().level_graph();
        const auto vertex=graph.vertex_id(npc->Position());
        if(!graph.valid_vertex_id(vertex)||!graph.inside(vertex,npc->Position()))return false;
        if(!npc->movement().cst_follow(vertex))return false;
        npc->cst_set_busy(true);
        // Once the native route settles, suppress competing local thinking.
        // Both the route and the hold expire without a fresh guest lease.
        npc->cst_host_idle(true,true);
        return true;
    }''')
edit(hook,'        else dialogue_submit(cst_dialogue::fields({}).c_str()); // enable guest mailbox',
    '        else dialogue_submit(cst_dialogue::fields(guest_dialogue_request()).c_str());')
edit(hook,'        dialogue_notice=view.talk.active?(view.talk.speaker==2?',
    '''        if(world_role()==2){
            dialogue_notice=guest_dialogue_hold(view.talk)?"Dialogue: guest NPC hold":"Dialogue: idle";
            return;
        }
        dialogue_notice=view.talk.active?(view.talk.speaker==2?''')
# The aligned rest path must not depend on a route being accepted near the actor.
# It retains native guard checks and never forces a scripted animation.
edit(hook,'            if(host.kind=="npc"){\n                Fvector goal;goal.set(host.x,host.y,host.z);',
    '''            if(host.kind=="npc"){
                const bool settled=confirmed.stationary.count(match.host_id)&&
                    cst_npc_binding::position_aligned(here,host)&&cst_exp::idle_lease(here,host);
                if(settled&&npc->cst_host_idle(true)){
                    ++npc_idle_applied;++managed_parked;
                    npc->cst_apply_pose(host.detail.yaw,
                        host.detail.locomotion?host.detail.stance:0,
                        host.detail.locomotion?host.detail.gait:0,true);
                    continue;
                }
                Fvector goal;goal.set(host.x,host.y,host.z);''')
# 0.75.0: replicate selected stationary native animation cycles by name.
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    copyfile("ci/cst_npc_rest_animation.hpp",folder/"cst_npc_rest_animation.hpp")
    detail.write_text('#include "cst_npc_rest_animation.hpp"\n'+detail.read_text(encoding="utf-8"),encoding="utf-8")
    edit(detail,'    Profile profile={};','    Profile profile={};\n    std::string rest_cycle={};\n    unsigned rest_phase=cst_rest_animation::unknown_phase;')
    edit(detail,'return profile_ok(d.profile)&&',
        'return cst_rest_animation::phase_valid(d.rest_phase)&&(d.rest_cycle.empty()?d.rest_phase==cst_rest_animation::unknown_phase:(d.present&&d.extended&&cst_rest_animation::clip_allowed(d.rest_cycle)&&(!cst_rest_animation::transition_allowed(d.rest_cycle)||d.rest_phase<cst_rest_animation::unknown_phase)))&&profile_ok(d.profile)&&')
    edit(detail,'''            if(!field.empty()){
                auto& p=d.profile;std::string icon,voice;
                if(field!="P"||!(in>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                   !display_name_decode(icon,p.icon)||!display_name_decode(voice,p.voice))return false;
                p.present=true;
            }''','''            if(field=="P"){
                auto& p=d.profile;std::string icon,voice;
                if(!(in>>p.template_id>>p.specific_id>>icon>>voice>>p.rank>>p.reputation>>p.community)||
                   !display_name_decode(icon,p.icon)||!display_name_decode(voice,p.voice))return false;
                p.present=true;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(!field.empty()){
                if(field!="R"||!(in>>d.rest_cycle)||!cst_rest_animation::clip_allowed(d.rest_cycle))return false;
                in>>std::ws;
                if(!in.eof()){
                    std::string phase_tag;
                    if(!(in>>phase_tag>>d.rest_phase)||phase_tag!="T"||d.rest_phase>=cst_rest_animation::unknown_phase)return false;
                }
            }''')
    edit(detail,"<<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;\n    }",
        "<<' '<<p.rank<<' '<<p.reputation<<' '<<p.community;\n    }\n    if(d.present&&d.extended&&!d.rest_cycle.empty()){out<<\" R \"<<d.rest_cycle;if(d.rest_phase<cst_rest_animation::unknown_phase)out<<\" T \"<<d.rest_phase;}")
    edit(detail,'equal_profile(a.profile,b.profile);','equal_profile(a.profile,b.profile)&&a.rest_cycle==b.rest_cycle&&a.rest_phase==b.rest_phase;')
manager=root/"stalker_animation_manager.h"
manager_cpp=root/"stalker_animation_manager.cpp"
manager_update=root/"stalker_animation_manager_update.cpp"
copyfile("ci/cst_stalker_rest_animation.inc",root/"cst_stalker_rest_animation.inc")
edit(manager,'#include "stalker_animation_pair.h"','#include <string>\n#include "cst_npc_rest_animation.hpp"\n#include "stalker_animation_pair.h"')
edit(manager,'    IKinematicsAnimated* m_skeleton_animated;','    IKinematicsAnimated* m_skeleton_animated=nullptr;')
edit(manager,'    CStalkerAnimationPair m_script;',
    '''    CStalkerAnimationPair m_script;
    CStalkerAnimationPair m_cst_rest_pair;
    cst_rest_animation::FiniteReplay m_cst_rest_replay;
    std::string m_cst_rest_name;
    u64 m_cst_rest_epoch=0;
    u32 m_cst_rest_until=0;
    mutable u32 m_cst_rest_sample_log_at=0;
    u32 m_cst_rest_grant_log_at=0;
    u32 m_cst_rest_play_log_at=0;
    bool m_cst_rest_playing=false;\n    unsigned m_cst_rest_phase=1000;\n    bool m_cst_rest_phase_pending=false;
    bool cst_rest_play();
    void cst_rest_reset();''')
edit(manager,'    virtual void update();','    virtual void update();\n    std::string cst_rest_sample(unsigned& phase) const;\n    bool cst_rest_grant(const std::string& name,unsigned phase);\n    void cst_rest_revoke(){m_cst_rest_epoch=0;m_cst_rest_until=0;}')
edit(manager_cpp,'m_legs(object), m_script(object), m_object(object)',
    'm_legs(object), m_script(object), m_cst_rest_pair(object), m_object(object)')
edit(manager_cpp,'void CStalkerAnimationManager::reinit()\n{','void CStalkerAnimationManager::reinit()\n{\n    cst_rest_reset();')
edit(manager_cpp,'void CStalkerAnimationManager::reload()\n{','void CStalkerAnimationManager::reload()\n{\n    cst_rest_reset();')
edit(manager_update,'#include "stalker_movement_manager_smart_cover.h"',
    '#include "stalker_movement_manager_smart_cover.h"\n#include "cst_stalker_rest_animation.inc"')
edit(manager_update,'    if (play_script())\n        return;',
    '    if (cst_rest_play())\n        return;\n\n    if (play_script())\n        return;')
edit(hook,'#include "cst_npc_binding.hpp"',
    '#include "cst_npc_binding.hpp"\n#include "ai/stalker/ai_stalker.h"\n#include "stalker_animation_manager.h"')
edit(hook,'                if(owner->IsTalking())d.flags|=4;',
    '''                if(auto* stalker=smart_cast<CAI_Stalker*>(monster)){
                    if(!d.story&&stalker->g_Alive()&&cst_rest_animation::stationary(std::abs(stalker->movement().speed())))
                        d.rest_cycle=stalker->animation().cst_rest_sample(d.rest_phase);
                }
                if(owner->IsTalking())d.flags|=4;''')
edit(hook,'                if(settled&&npc->cst_host_idle(true)){',
    '''                if(settled&&npc->cst_host_idle(true)){
                    if(confirmed.rest_confirmed.count(match.host_id))
                        if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                            stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase);''')
# 0.75.2: observe visual-only stationary host scripted activities separately
# from movement, health, script execution and ordinary native AI ownership.
edit(hook,'        const auto& matches=confirmed.confirmed;',
    '''        const auto& matches=confirmed.confirmed;
        unsigned activity_applied=0;
        for(const auto& visual:confirmed.script_visual){
            const auto& remote=replica.records.at(visual.host_id);
            if(!visual.local_id||visual.local_id>65536)continue;
            auto* object=level.Objects.net_Find(static_cast<u16>(visual.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->cst_can_follow())continue;
            const auto local=describe(*stalker,map);
            if(!cst_npc_binding::activity_eligible(local,remote))continue;
            if(stalker->animation().cst_rest_grant(remote.detail.rest_cycle,remote.detail.rest_phase))
                ++activity_applied;
        }''')
edit(hook,'human_routes=%u parked=%u deferred=%u','human_routes=%u parked=%u deferred=%u activity_visual=%u')
edit(hook,'managed_routed,managed_parked,managed_deferred);','managed_routed,managed_parked,managed_deferred,activity_applied);')
# 0.75.3: bounded observed attachment sections; local LTX defines all assets,
# bones and offsets. Unknown observation is distinct from a confirmed empty list.
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    copyfile("ci/cst_npc_props.hpp",folder/"cst_npc_props.hpp")
    edit(detail,'#include "cst_npc_rest_animation.hpp"',
        '#include "cst_npc_rest_animation.hpp"\n#include "cst_npc_props.hpp"')
    edit(detail,'    unsigned rest_phase=cst_rest_animation::unknown_phase;',
        '    unsigned rest_phase=cst_rest_animation::unknown_phase;\n    std::string props={};')
    edit(detail,'inline bool valid(const Detail& d) {',
        '''inline bool valid(const Detail& d) {
    cst_npc_props::Sections props;
    if(!d.props.empty()&&(!d.present||!d.extended||!cst_npc_props::decode(d.props,props)))return false;''')
    edit(detail,'''            if(!field.empty()){
                if(field!="R"||!(in>>d.rest_cycle)||!cst_rest_animation::clip_allowed(d.rest_cycle))return false;
                in>>std::ws;
                if(!in.eof()){
                    std::string phase_tag;
                    if(!(in>>phase_tag>>d.rest_phase)||phase_tag!="T"||d.rest_phase>=cst_rest_animation::unknown_phase)return false;
                }
            }''','''            if(field=="R"){
                if(!(in>>d.rest_cycle)||!cst_rest_animation::clip_allowed(d.rest_cycle))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
                if(field=="T"){
                    if(!(in>>d.rest_phase)||d.rest_phase>=cst_rest_animation::unknown_phase)return false;
                    in>>std::ws;
                    if(!in.eof()){if(!(in>>field))return false;}else field.clear();
                }
            }
            if(!field.empty()){
                cst_npc_props::Sections props;
                if(field!="J"||!(in>>d.props)||!cst_npc_props::decode(d.props,props))return false;
            }''')
    edit(detail,'a.rest_phase==b.rest_phase;','a.rest_phase==b.rest_phase&&a.props==b.props;')
    edit(detail,'out<<" T "<<d.rest_phase;}','out<<" T "<<d.rest_phase;}\n    if(d.present&&d.extended&&!d.props.empty())out<<" J "<<d.props;')
owner=root/"attachment_owner.h"
owner_cpp=root/"attachment_owner.cpp"
copyfile("ci/cst_npc_props_native.inc",root/"cst_npc_props_native.inc")
edit(owner,'class CGameObject;','#include <string>\n#include <vector>\nclass IRenderVisual;\nclass CGameObject;')
edit(owner,'    xr_vector<CAttachableItem*> m_attached_objects;',
    '''    xr_vector<CAttachableItem*> m_attached_objects;
private:
    struct CstPropVisual {
        std::string section;
        IRenderVisual* visual=nullptr;
        u16 bone=u16(-1);
        Fmatrix offset{},transform{};
    };
    std::vector<CstPropVisual> m_cst_props;
    std::string m_cst_prop_wire;
    IRenderVisual* m_cst_prop_model=nullptr;
    u64 m_cst_prop_epoch=0;
    u32 m_cst_prop_until=0;
    bool cst_prop_permitted(const std::string& section) const;
public:
    std::string cst_props_observe() const;
    bool cst_props_grant(const std::string& wire);
    void cst_props_clear();
    void cst_props_tick();
    void cst_props_render(u32 context_id,IRenderable* root,const char* active);''')
edit(owner_cpp,'CAttachmentOwner::~CAttachmentOwner() {}',
    '#include "cst_npc_props_native.inc"\nCAttachmentOwner::~CAttachmentOwner() {cst_props_clear();}')
edit(owner_cpp,'void CAttachmentOwner::reinit() { VERIFY(m_attached_objects.empty()); }',
    'void CAttachmentOwner::reinit() { cst_props_clear(); VERIFY(m_attached_objects.empty()); }')
for method in ('reload(LPCSTR section)','net_Destroy()','reattach_items()'):
    anchor='void CAttachmentOwner::'+method+'\n{'
    edit(owner_cpp,anchor,anchor+'\n    cst_props_clear();')
edit(root/"InventoryOwner.cpp",'void CInventoryOwner::UpdateInventoryOwner(u32 deltaT)\n{',
    'void CInventoryOwner::UpdateInventoryOwner(u32 deltaT)\n{\n    cst_props_tick();')
edit(root/"InventoryOwner.cpp",'    CAttachmentOwner::renderable_Render(context_id, root);',
    '''    CAttachmentOwner::renderable_Render(context_id, root);
    if(is_alive()&&!IsTalking()&&!IsTrading()){
        const auto* active=inventory().ActiveItem();
        const auto section=active?active->object().cNameSect():shared_str();
        cst_props_render(context_id,root,section.c_str());
    }''')
edit(hook,'                    if(!d.story&&stalker->g_Alive()&&cst_rest_animation::stationary(std::abs(stalker->movement().speed())))',
    '''                    if(!d.story&&stalker->g_Alive())d.props=stalker->cst_props_observe();
                    if(!d.story&&stalker->g_Alive()&&cst_rest_animation::stationary(std::abs(stalker->movement().speed())))''')
edit(hook,'        unsigned activity_applied=0;',
    '''        unsigned activity_applied=0,props_applied=0;
        for(const auto& visual:confirmed.props_visual){
            if(props_applied>=24||!visual.local_id||visual.local_id>65536)continue;
            const auto& remote=replica.records.at(visual.host_id);
            auto* object=level.Objects.net_Find(static_cast<u16>(visual.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->cst_can_follow()||
                stalker->Position().distance_to_sqr(actor.Position())>900.f)continue;
            const auto local=describe(*stalker,map);
            if(!cst_npc_binding::props_eligible(local,remote))continue;
            if(stalker->cst_props_grant(remote.detail.props))++props_applied;
        }''')
edit(hook,'deferred=%u activity_visual=%u','deferred=%u activity_visual=%u props_visual=%u')
edit(hook,'managed_deferred,activity_applied);','managed_deferred,activity_applied,props_applied);')
# 0.75.4: optional sound observation S, following R/T/J metadata.
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    copyfile("ci/cst_npc_audio.hpp",folder/"cst_npc_audio.hpp")
    edit(detail,'#include "cst_npc_props.hpp"','#include "cst_npc_props.hpp"\n#include "cst_npc_audio.hpp"')
    edit(detail,'    std::string props={};','    std::string props={};\n    std::string audio={};')
    edit(detail,'    cst_npc_props::Sections props;\n    if(!d.props.empty()',
        '    cst_npc_audio::Sample audio;\n    if(!d.audio.empty()&&(!d.present||!d.extended||!cst_npc_audio::decode(d.audio,audio)))return false;\n    cst_npc_props::Sections props;\n    if(!d.props.empty()')
    edit(detail,'''            if(!field.empty()){
                cst_npc_props::Sections props;
                if(field!="J"||!(in>>d.props)||!cst_npc_props::decode(d.props,props))return false;
            }''','''            if(field=="J"){
                cst_npc_props::Sections props;
                if(!(in>>d.props)||!cst_npc_props::decode(d.props,props))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(!field.empty()){
                cst_npc_audio::Sample audio;
                if(field!="S"||!(in>>d.audio)||!cst_npc_audio::decode(d.audio,audio))return false;
            }''')
    edit(detail,'a.props==b.props;','a.props==b.props&&a.audio==b.audio;')
    edit(detail,'out<<" J "<<d.props;','out<<" J "<<d.props;\n    if(d.present&&d.extended&&!d.audio.empty())out<<" S "<<d.audio;')
copyfile("ci/cst_npc_audio_native.inc",root/"cst_npc_audio_native.inc")
sound=root/"sound_player.h"
sound_cpp=root/"sound_player.cpp"
edit(sound,'#include "Random.hpp"','#include "Random.hpp"\n#include "cst_npc_audio.hpp"')
edit(sound,'        bool m_started;','        bool m_started;\n        u64 m_cst_event=0;\n        u32 m_cst_started=0;')
edit(sound,'            m_started = true;','            m_started = true;\n            m_cst_event=++cst_npc_audio::sequence;\n            m_cst_started=Device.dwTimeGlobal;')
edit(sound,'    shared_str m_sound_prefix;\n\n    IC Fvector',
    '''    shared_str m_sound_prefix;
    ref_sound m_cst_audio_sound;
    cst_npc_audio::Events m_cst_audio_events;
    u64 m_cst_audio_epoch=0;
    u32 m_cst_audio_until=0;
    void cst_audio_stop();
    void cst_audio_tick();
    IC Fvector''')
edit(sound,'    virtual ~CSoundPlayer();','    virtual ~CSoundPlayer();\n    std::string cst_audio_observe() const;\n    bool cst_audio_grant(unsigned host,const std::string& wire);\n    void cst_audio_clear();')
edit(sound_cpp,'CSoundPlayer::CSoundPlayer(IGameObject* object)',
    '#include "cst_npc_audio_native.inc"\n\nCSoundPlayer::CSoundPlayer(IGameObject* object)')
edit(sound_cpp,'void CSoundPlayer::clear()\n{','void CSoundPlayer::clear()\n{\n    cst_audio_clear();')
edit(sound_cpp,'void CSoundPlayer::unload()\n{','void CSoundPlayer::unload()\n{\n    cst_audio_clear();')
edit(sound_cpp,'void CSoundPlayer::reinit() {}','void CSoundPlayer::reinit() {cst_audio_clear();}')
edit(sound_cpp,'    update_playing_sounds();','    update_playing_sounds();\n    cst_audio_tick();')
edit(hook,'#include "stalker_animation_manager.h"','#include "stalker_animation_manager.h"\n#include "sound_player.h"')
edit(hook,'                    if(!d.story&&stalker->g_Alive())d.props=stalker->cst_props_observe();',
    '''                    if(!d.story&&stalker->g_Alive()){
                        d.props=stalker->cst_props_observe();
                        d.audio=stalker->sound().cst_audio_observe();
                    }''')
edit(hook,'        unsigned activity_applied=0,props_applied=0;',
    '''        unsigned activity_applied=0,props_applied=0,audio_applied=0;
        auto audio_frame=[&](const cst_native::Match& match,bool scripted){
            if(!match.local_id||match.local_id>65536)return;
            const auto& remote=replica.records.at(match.host_id);
            if(remote.detail.audio.empty()||(remote.detail.audio!="-"&&audio_applied>=16))return;
            auto* object=level.Objects.net_Find(static_cast<u16>(match.local_id-1));
            auto* stalker=smart_cast<CAI_Stalker*>(object);
            if(!stalker||!stalker->g_Alive()||stalker->getDestroy()||stalker->H_Parent()||
                stalker->Position().distance_to_sqr(actor.Position())>1600.f)return;
            const auto local=describe(*stalker,map);
            if(scripted?!cst_npc_binding::activity_eligible(local,remote):
                !cst_npc_binding::eligible(local,remote))return;
            const bool accepted=stalker->sound().cst_audio_grant(replica.owner,remote.detail.audio);
            if(accepted&&remote.detail.audio!="-")++audio_applied;
        };
        for(const auto& match:matches)audio_frame(match,false);
        for(const auto& match:confirmed.script_visual)audio_frame(match,true);''')
edit(hook,'activity_visual=%u props_visual=%u','activity_visual=%u props_visual=%u audio_visual=%u')
edit(hook,'activity_applied,props_applied);','activity_applied,props_applied,audio_applied);')
# 0.76.0: unify ordinary human route/rest authority and keep native
# movement updates running while the competing guest planner is paused.
# Do not skip the full schedule branch: it also emits native network updates.
stalker_cpp=root/"ai/stalker/ai_stalker.cpp"
# Earlier overlays already moved the idle lease inside the native local
# schedule branch (Build 75 source diagnostics, lines 980-983). Preserve it
# and the native networking/feel-touch updates, rather than patching the
# obsolete outer Remote() predicate or the already-gated Think branch.
edit(stalker_cpp,'''        if (cst_idle_lease_active())
        {
            // Host idle lease: only suppress local decision making.
        }''','''        if (cst_idle_lease_active())
        {
            // Host idle lease: suppress only local decision making.
            // Native scheduled object updates below must still execute.
        }''')
edit(stalker_cpp,'#include "ai_stalker.h"','#include "ai_stalker.h"\n#include "cst_ai_authority.hpp"')
edit(stalker_cpp,'    brain().update(update_delta);',
    '''    // Keep movement().update below. Only the independent decision
    // planner yields to a currently valid, safe host route.
    if(!cst_ai_authority::planner_owned(cst_can_follow(),movement().cst_follow_active(),false))
        brain().update(update_delta);''')
# Revalidate both the object guards and the graph route when testing the lease.
edit(root/"movement_manager.cpp",
    'return m_cst_vertex!=u32(-1)&&cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)&&m_path_type==ePathTypeLevelPath;',
    '''return m_cst_vertex!=u32(-1)&&cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)&&
        m_path_type==ePathTypeLevelPath&&enabled()&&object().cst_can_follow()&&
        ai().get_level_graph()&&ai().level_graph().valid_vertex_id(m_cst_vertex)&&restrictions().accessible(m_cst_vertex);''')
# A newly protected or invalid route must not be restored by a stale lease.
edit(root/"cst_npc_follow.inc",'if (restore && ai().level_graph().valid_vertex_id(m_cst_local_vertex) && restrictions().accessible(m_cst_local_vertex)) {',
    'if (restore && object().cst_can_follow() && ai().get_level_graph() && ai().level_graph().valid_vertex_id(m_cst_local_vertex) && restrictions().accessible(m_cst_local_vertex)) {')
edit(hook,'''                const bool settled=confirmed.stationary.count(match.host_id)&&
                    cst_npc_binding::position_aligned(here,host)&&cst_exp::idle_lease(here,host);''',
    '''                const auto authority=cst_npc_binding::authority_mode(here,host,true,
                    confirmed.stationary.count(match.host_id)!=0);
                const bool settled=authority==cst_ai_authority::Mode::Rest&&cst_exp::idle_lease(here,host);''')
edit(hook,'if(cst_npc_binding::managed_route(here,host)&&ai().get_level_graph()&&',
    'if((authority==cst_ai_authority::Mode::Route||authority==cst_ai_authority::Mode::Rest)&&cst_npc_binding::managed_route(here,host)&&ai().get_level_graph()&&')
edit(hook,'''            if(scripted?!cst_npc_binding::activity_eligible(local,remote):
                !cst_npc_binding::eligible(local,remote))return;''',
    '            if(!cst_npc_binding::presentation_eligible(local,remote,scripted))return;')
# Preserve diagnostic counters but show that managed routes own decisions.
edit(hook,'human_routes=%u parked=%u deferred=%u activity_visual=%u props_visual=%u audio_visual=%u',
    'human_routes=%u parked=%u deferred=%u activity_visual=%u props_visual=%u audio_visual=%u authority=host_route_rest')
# 0.76.1: one accepted snapshot yields one semantic state plan per NPC.
# Consumers retain native checks; no new script actions.
edit(hook,'''                const auto authority=cst_npc_binding::authority_mode(here,host,true,
                    confirmed.stationary.count(match.host_id)!=0);''',
    '''                const auto* plan=confirmed.plan(match.host_id);
                const auto authority=plan?plan->mode:cst_ai_authority::Mode::Local;''')
edit(hook,'if(confirmed.rest_confirmed.count(match.host_id))',
    'if(plan&&plan->animation&&confirmed.rest_confirmed.count(match.host_id))')
edit(hook,'                        if(parked){++npc_idle_applied;++managed_parked;}',
    '''                        if(parked){
                            ++npc_idle_applied;++managed_parked;
                            if(plan&&plan->animation)
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                                    stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase);
                        }''')
edit(hook,'        for(const auto& visual:confirmed.script_visual){',
    '''        for(const auto& visual:confirmed.script_visual){
            const auto* plan=confirmed.plan(visual.host_id);
            if(!plan||!plan->animation)continue;''')
edit(hook,'        for(const auto& visual:confirmed.props_visual){',
    '''        for(const auto& visual:confirmed.props_visual){
            const auto* plan=confirmed.plan(visual.host_id);
            if(!plan||!plan->props)continue;''')
edit(hook,'        auto audio_frame=[&](const cst_native::Match& match,bool scripted){',
    '''        auto audio_frame=[&](const cst_native::Match& match,bool scripted){
            const auto* plan=confirmed.plan(match.host_id);
            if(!plan||!plan->audio)return;''')
edit(hook,'authority=host_route_rest','authority=host_state_machine states=%u changes=%u')
edit(hook,'activity_applied,props_applied,audio_applied);',
    'activity_applied,props_applied,audio_applied,static_cast<unsigned>(confirmed.states.size()),confirmed.state_changed);')
# 0.76.2: native load incarnation, independent of persistent matching key.
# Optional U field; zero/absent is legacy unknown.
for folder in (Path("src"),Path("engine"),root):
    detail=folder/"cst_npc_detail.hpp"
    edit(detail,'    std::string audio={};','    std::string audio={};\n    uint64_t instance=0;')
    edit(detail,'    cst_npc_audio::Sample audio;\n    if(!d.audio.empty()',
        '    if(d.instance&&(!d.present||!d.extended))return false;\n    cst_npc_audio::Sample audio;\n    if(!d.audio.empty()')
    edit(detail,'''            if(!field.empty()){
                cst_npc_audio::Sample audio;
                if(field!="S"||!(in>>d.audio)||!cst_npc_audio::decode(d.audio,audio))return false;
            }''','''            if(field=="S"){
                cst_npc_audio::Sample audio;
                if(!(in>>d.audio)||!cst_npc_audio::decode(d.audio,audio))return false;
                in>>std::ws;
                if(!in.eof()){if(!(in>>field))return false;}else field.clear();
            }
            if(!field.empty()){
                std::string serial;
                if(field!="U"||!(in>>serial)||
                    !cst_npc_audio::number(serial,(std::numeric_limits<uint64_t>::max)(),d.instance)||!d.instance)return false;
            }''')
    edit(detail,'a.audio==b.audio;','a.audio==b.audio&&a.instance==b.instance;')
    edit(detail,'out<<" S "<<d.audio;','out<<" S "<<d.audio;\n    if(d.present&&d.extended&&d.instance)out<<" U "<<d.instance;')
edit(root/"CustomMonster.h",'    bool cst_idle_parked=false;',
    '    bool cst_idle_parked=false;\n    u64 cst_instance_=0;')
edit(root/"CustomMonster.h",'    void cst_clear_leases();',
    '    void cst_clear_leases();\n    u64 cst_instance() const{return cst_instance_;}')
edit(root/"CustomMonster.cpp",'void CCustomMonster::reinit()\n{\n    cst_clear_leases();',
    'void CCustomMonster::reinit()\n{\n    cst_instance_=cst_ai_authority::next_instance();\n    cst_clear_leases();')
edit(root/"CustomMonster.cpp",'bool CCustomMonster::net_Spawn(CSE_Abstract* DC)\n{',
    'bool CCustomMonster::net_Spawn(CSE_Abstract* DC)\n{\n    cst_instance_=cst_ai_authority::next_instance();')
edit(root/"CustomMonster.cpp",'void CCustomMonster::net_Destroy()\n{\n    cst_clear_leases();',
    'void CCustomMonster::net_Destroy()\n{\n    cst_instance_=0;\n    cst_clear_leases();')
edit(hook,'                        d.props=stalker->cst_props_observe();',
    '                        d.instance=stalker->cst_instance();\n                        d.props=stalker->cst_props_observe();')
# Revalidate instance at each native application, not only at matching time.
edit(hook,'            if(!cst_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){++native_skipped;continue;}',
    '''            const auto* plan=confirmed.current_plan(here,host);
            if((host.kind=="npc"&&!plan)||!cst_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){
                ++native_skipped;continue;
            }''')
edit(hook,'''                const auto* plan=confirmed.plan(match.host_id);
                const auto authority=plan?plan->mode:cst_ai_authority::Mode::Local;''',
    '''                const auto authority=plan->mode;
                // A newly observed moving state must revoke the old rest
                // grant before the native route controller resumes.
                if(authority==cst_ai_authority::Mode::Route){
                    npc->cst_release_idle();
                    if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                        stalker->animation().cst_rest_revoke();
                }''')
edit(hook,'            if(!cst_npc_binding::presentation_eligible(local,remote,scripted))return;',
    '            if(!cst_npc_binding::current_instance(*plan,local,remote)||!cst_npc_binding::presentation_eligible(local,remote,scripted))return;')
edit(hook,'            if(!cst_npc_binding::props_eligible(local,remote))continue;',
    '            if(!cst_npc_binding::current_instance(*plan,local,remote)||!cst_npc_binding::props_eligible(local,remote))continue;')
edit(hook,'            if(!cst_npc_binding::activity_eligible(local,remote))continue;',
    '            if(!cst_npc_binding::current_instance(*plan,local,remote)||!cst_npc_binding::activity_eligible(local,remote))continue;')
edit(hook,'authority=host_state_machine states=%u changes=%u',
    'authority=host_state_machine states=%u changes=%u activated=%u retired=%u rebound=%u')
edit(hook,'static_cast<unsigned>(confirmed.states.size()),confirmed.state_changed);',
    'static_cast<unsigned>(confirmed.states.size()),confirmed.state_changed,confirmed.activated,confirmed.retired,confirmed.rebound);')
# 0.76.3: native Clear Sky menu list instead of custom dashboard.
# Source includes were installed by earlier overlays; keep original XML.
edit(menu_header,'    bool CstPanelOpen();',
    '    bool m_cst_native_capture=false;\n    bool m_cst_native_active=false,m_cst_native_old_shniaga=false;\n    Fvector2 m_cst_native_row_size{};\n    u32 m_cst_native_row_color=0;\n    bool CstPanelOpen();')
edit(menu,'''    if(m_page==epi_cst&&m_cst_panel){
        if(btn<0||static_cast<std::size_t>(btn)>=m_cst_rows.size())return;
        m_selected=m_cst_buttons[btn];m_selected_btn=btn;CstPanelRefresh();return;
    }''','''    if(m_page==epi_cst){
        if(btn<0||static_cast<std::size_t>(btn)>=m_cst_rows.size()||static_cast<std::size_t>(btn)>=m_cst_buttons.size())return;
        if(m_selected_btn==btn&&m_selected==m_cst_buttons[btn])return;
        m_selected=m_cst_buttons[btn];m_selected_btn=btn;
        m_view->ForceUpdate();
        Frect view,row;m_view->GetAbsoluteRect(view);m_selected->GetAbsoluteRect(row);
        if(row.y1<view.y1||row.y2>view.y2){
            m_view->ScrollToWindow(m_selected);
            m_view->ForceUpdate();
        }
        // No animated magnifier over the CST text. Selection and click
        // use the same logical row index, independent of XML list direction.
        m_sound->whell_Click();
        CstPanelRefresh();
        return;
    }''')
edit(menu,'''    if(m_page==epi_cst&&m_cst_panel){
        m_sound->music_Update();CUIWindow::Update();return;
    }''','''    if(m_page==epi_cst){m_sound->music_Update();CUIWindow::Update();return;}''')
# Capture size and color from a real original native menu button.
edit(root/"ui/cst_native_panel.inc",'''    m_view->Show(true);m_view->Enable(true);''','''    m_view->Show(true);m_view->Enable(true);
    if(!m_buttons.empty()&&m_buttons.front()){
        m_cst_native_row_size=m_buttons.front()->GetWndSize();
        m_cst_native_row_color=m_buttons.front()->GetTextColor();
        for(auto* item:m_cst_buttons)item->SetFont(m_buttons.front()->GetFont());
    }else if(!m_cst_buttons.empty()&&m_cst_native_row_size.y<=0.f){
        m_cst_native_row_size=m_cst_buttons.front()->GetWndSize();
        m_cst_native_row_color=m_cst_buttons.front()->GetTextColor();
    }
    if(!std::isfinite(m_cst_native_row_size.y)||m_cst_native_row_size.y<12.f)
        m_cst_native_row_size.y=24.f;''')
# 0.76.4: data-only lobby/server columns within the original native scroll list.
copyfile("ci/cst_lobby_table.hpp",root/"ui/cst_lobby_table.hpp")
copyfile("ci/cst_lobby_table.hpp","src/cst_lobby_table.hpp")
# Native model and pre-session headers live beside the menu header in xrGame/ui.
copyfile("ci/cst_native_model.hpp","src/cst_native_model.hpp")
copyfile("ci/cst_lobby_table_test.cpp","tests/cst_lobby_table_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_lobby_table_test tests/cst_lobby_table_test.cpp)\nadd_test(NAME native_lobby_table COMMAND cst_lobby_table_test)\n")
edit(menu_header,'    bool m_cst_native_capture=false;',
    '''    CUIStatic* m_cst_table_header=nullptr;
    CUIStatic* m_cst_table_summary=nullptr;
    CUIStatic* m_cst_table_head[4]{};
    CUIStatic* m_cst_table_cells[8][4]{};
    void CstTableReset();
    void CstTableSetup();
    void CstTableRefresh();
    bool m_cst_native_capture=false;''')
# Build 76 confirmed the earlier overlay already uses the active row count.
# Assert that invariant instead of applying the same replacement twice.
menu_source=menu.read_text(encoding="utf-8")
if menu_source.count('else if(m_page==epi_cst)return static_cast<int>(m_cst_rows.size());')!=1 or 'else if(m_page==epi_cst)return static_cast<int>(m_cst_buttons.size());' in menu_source:
    raise RuntimeError("Native cooperative menu active-row count mismatch")
# 0.76.6: stabilize ordinary human arrival/rest. Preserve protected
# native script execution; no forced movement or animation of story NPCs.
edit(hook,'''                const bool settled=authority==cst_ai_authority::Mode::Rest&&cst_exp::idle_lease(here,host);
                if(settled&&npc->cst_host_idle(true)){
                    if(plan&&plan->animation&&confirmed.rest_confirmed.count(match.host_id))
                        if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                            stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase);
                    ++npc_idle_applied;++managed_parked;
                    npc->cst_apply_pose(host.detail.yaw,
                        host.detail.locomotion?host.detail.stance:0,
                        host.detail.locomotion?host.detail.gait:0,true);
                    continue;
                }''','''                // A settled target must not cancel the route and restore
                // the pre-network local destination. Park at the guest's
                // current graph vertex, not a new path into the campfire.
                const bool settled=authority==cst_ai_authority::Mode::Rest&&
                    cst_npc_binding::position_aligned(here,host)&&
                    confirmed.stationary.count(match.host_id);
                if(settled&&ai().get_level_graph()){
                    Fvector at;at.set(here.x,here.y,here.z);
                    const auto& graph=ai().level_graph();
                    const auto vertex=graph.vertex_id(at);
                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,at)&&
                       npc->movement().cst_follow(vertex)){
                        // A stale host walk gait is not a rest command.
                        npc->cst_apply_pose(host.detail.yaw,
                            host.detail.locomotion?host.detail.stance:0,1,true);
                        ++rest_braked;
                        if(cst_exp::idle_lease(here,host)&&npc->cst_host_idle(true,true)){
                            ++npc_idle_applied;++managed_parked;
                            if(plan&&plan->animation&&confirmed.rest_confirmed.count(match.host_id)){
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){
                                    if(stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase))
                                        ++rest_granted;
                                    else ++rest_rejected;
                                }
                            }else ++rest_waiting;
                        }
                        continue;
                    }
                }''')
edit(hook,'unsigned routed=0, outside=0, close=0, managed_routed=0, managed_parked=0, managed_deferred=0;',
    'unsigned routed=0, outside=0, close=0, managed_routed=0, managed_parked=0, managed_deferred=0, rest_braked=0, rest_granted=0, rest_rejected=0, rest_waiting=0;')
edit(hook,'''                            if(plan&&plan->animation)
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                                    stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase);''',
    '''                            if(plan&&plan->animation){
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){
                                    if(stalker->animation().cst_rest_grant(host.detail.rest_cycle,host.detail.rest_phase))
                                        ++rest_granted;
                                    else ++rest_rejected;
                                }
                            }else ++rest_waiting;''')
edit(hook,'host.detail.locomotion?host.detail.gait:0,parked);',
    'parked?1u:(host.detail.locomotion?host.detail.gait:0),parked);')
# The parked path still needs a movement update to consume target Stand.
# The planner itself remains paused by the existing route lease.
edit(stalker_cpp,'''            // Host idle lease: suppress only local decision making.
            // Native scheduled object updates below must still execute.''',
    '''            // Host idle lease: suppress only local decision making.
            // Advance the parked native controller so Stand becomes current.
            if(movement().cst_follow_active())
                movement().update(Device.dwTimeGlobal-m_dwLastUpdateTime);''')
edit(hook,'authority=host_state_machine states=%u changes=%u activated=%u retired=%u rebound=%u',
    'authority=host_state_machine states=%u changes=%u activated=%u retired=%u rebound=%u rest_braked=%u rest_granted=%u rest_rejected=%u rest_waiting=%u')
edit(hook,'confirmed.state_changed,confirmed.activated,confirmed.retired,confirmed.rebound);',
    'confirmed.state_changed,confirmed.activated,confirmed.retired,confirmed.rebound,rest_braked,rest_granted,rest_rejected,rest_waiting);')
# 0.76.7: held item is an optional visual observation in the existing
# bounded presentation token, never an inventory/action command.
edit(hook,'observe_player_effects(*actor)}).c_str()))',
    'observe_player_effects(*actor)},cst_attachment::held(*actor),cst_attachment::torch_on(*actor)).c_str()))')
# 0.76.8: reconcile existing main-story roots only after their local
# children completed, with the same positive-info/no-side-effect guard.
quest_manager=root/"GametaskManager.cpp"
edit(quest_manager,'''                bool cst_remote_completion=false;
                if(state==eTaskStateInProgress&&i!=ROOT_TASK_OBJECTIVE&&
                   t->GetTaskType()==eTaskTypeStoryline&&''','''                bool cst_remote_completion=false;
                std::string cst_local_root;
                if(i==ROOT_TASK_OBJECTIVE&&obj.m_ReceiveTime==obj.m_TimeToComplete){
                    for(TASK_OBJECTIVE_ID k=0;k<objectives;++k){
                        const auto st=t->ObjectiveState(k);
                        cst_local_root+=st==eTaskStateCompleted?'2':st==eTaskStateInProgress?'1':st==eTaskStateFail?'0':'x';
                    }
                }
                const bool cst_root_ready=cst_quest_execution::Gate::root_ready(cst_local_root);
                if(state==eTaskStateInProgress&&(i!=ROOT_TASK_OBJECTIVE||cst_root_ready)&&
                   t->GetTaskType()==eTaskTypeStoryline&&''')
edit(quest_manager,'''                        static_cast<unsigned>(i),required)){''','''                        static_cast<unsigned>(i),required,cst_story::Clock::now(),cst_local_root)){''')
edit(quest_manager,'''                if ((state == eTaskStateFail) || (state == eTaskStateCompleted)){
                    if(cst_remote_completion)''','''                // Delay only comparable declarative roots while host is
                // still in progress. Local story is never permanently blocked.
                if(state==eTaskStateCompleted&&i==ROOT_TASK_OBJECTIVE&&cst_root_ready&&
                   t->GetTaskType()==eTaskTypeStoryline&&
                   !obj.m_completeInfos.empty()&&obj.m_failInfos.empty()&&
                   obj.m_complete_lua_functions.empty()&&obj.m_fail_lua_functions.empty()&&
                   obj.m_lua_functions_on_complete.empty()&&obj.m_lua_functions_on_fail.empty()&&
                   obj.m_infos_on_complete.empty()&&obj.m_infos_on_fail.empty()&&
                   !obj.m_pScriptHelper.not_empty()&&
                   !cst_quest_execution::gate.root_permits(Level().name().c_str()?Level().name().c_str():"",
                       t->m_ID.c_str()?t->m_ID.c_str():"",static_cast<unsigned>(t->GetTaskType()),cst_local_root))
                    continue;
                if ((state == eTaskStateFail) || (state == eTaskStateCompleted)){
                    if(cst_remote_completion)''')
edit(hook,'            story_apply_focus(level,j,h->second.journal);',
    '''            story_hud+=" | "+cst_quest::differences_notice(cst_quest::differences(h->second.journal,j));
            story_apply_focus(level,j,h->second.journal);''')
copyfile("ci/shared_quest_execution_test.cpp","tests/shared_quest_execution_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_shared_quest_execution_test tests/shared_quest_execution_test.cpp)\nadd_test(NAME shared_quest_execution COMMAND cst_shared_quest_execution_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.5"','version="0.78.0"')
edit("src/cst_coop_menu.cpp","0.65.5","0.78.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.5",','row("CLEAR SKY TOGETHER 0.78.0",')
edit(hook,"[CST 0.65.5] frame hook active:","[CST 0.78.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.5","0.78.0")
old=Path("ci-runtime/CST_0.65.5_README.txt")
new=old.with_name("CST_0.78.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.5 - Join in Progress","0.78.0 - Stabilization Release",1)+"""

Campaign Stabilization validation candidate: bounded late-join reservation
deadlines, cancellation cleanup and regression coverage. Full native
compilation and multiplayer playtesting are separate release gates.
See CAMPAIGN_STABILIZATION_0660.md.

0.74.1 Native Transition Fix: restore and release the cooperative menu
before normal engine shutdown; record the actual original process exit
code. Preserve the validated handoff and profile locks. Managed native
servers stop normally after 15 seconds with no players, open control
connections or reservations, once gameplay has occurred. Unmanaged
servers are unaffected. Keep the campaign and both save profiles.
Exact cause of the reported Fatal Error remains unconfirmed.

0.74.2 NPC Authority & Movement: confirmed human NPCs renew native
navigation even inside the old deadband. Matching graph targets do not
force position transforms or rebuild identical destinations. A settled
guest can park while retaining the host route; the legacy expansion pass
does not compete for human locomotion. Protected or inaccessible goals
defer, and new logs report human_routes, parked and deferred. Mutant
reconciliation remains on the existing path. This is bounded movement
authority, not full scripted, combat or A-Life ownership. Playtest needed.

0.74.3 World Item Replication: guests render up to 24 missing nearby
host ground items using local installed meshes, confirmed identity,
fresh snapshots and duplicate suppression. Movement and disappearance
update the render-only replicas. Native pickup, ammo, item orientation,
guest-to-host drops and shared inventory transfer are NOT implemented
by these previews. Never treat a preview as an owned game object.

0.74.4 Shared Quest Execution: enable guest coordination for existing
main-story child objectives with purely positive info predicates and no
objective-specific actions. Require two independently received matching
host observations and the required host info flags. Apply through the
native task manager, only while the local objective is in progress.
The ordinary global task-state notification still runs; test profiles
and playtesting are required. No new task creation, forced root tasks,
rewards, failure mirroring, flag writes or arbitrary Lua replication.
Disable with cst_story execution off; enable with execution on.

0.74.5 Cooperative Stabilization: keep ordinary humans on a single
route-preserving hold path, clear all idle grants together, separate
journal reporting from fresh objective execution, reject inconsistent
cached samples, and validate ground-preview lifetime and identity.
See COOPERATIVE_STABILIZATION_0745.md for the two-player acceptance test.
This is a candidate, not proof of full campaign or inventory replication.

0.74.6 Native Shutdown Fix: committed native profile transitions now
quiesce the UI without rebuilding the ordinary menu. Preserve the
normal quit command and staged worker validation. Record teardown
phases and C++/structured error details independently of the original
engine log in cst_profiles/service_logs/cst_shutdown.<PID>.log.
The exact cause of the reported late termination is not yet proven;
verify ordinary exit and host/guest handoffs in game.

0.74.7 Engine Lifecycle Fix: close any remaining live level through
the native net_Stop/DestroyLevel/Disconnect path before Device.Shutdown.
Keep the ALife graph ownership assertion intact. Explicitly stop and
join task workers before destroying the scheduler and filesystem;
restore SDL's previous log callback before closing the engine log.
The independent fault trace now identifies a module-relative location
and, when available, the faulting thread name. The precise source of
the late access violation from Build 73 is still unconfirmed.
See ENGINE_LIFECYCLE_0747.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.5","0.78.0",1)+
    "\n0.74.1: очистка меню до перезапуска, диагностика кода завершения процесса, автоостановка локального сервера после выхода всех игроков.\n"
    "0.74.2: единый маршрут обычных NPC по данным хоста, удержание маршрута при остановке, отсутствие принудительного смещения при недоступной цели.\n"
    "0.74.3: визуальные копии отсутствующих предметов хоста; синхронизация позиции и исчезновения без создания дубликатов в инвентаре.\n"
    "0.74.4: подтверждённое завершение существующих простых целей хоста через штатный менеджер задач гостя.\n"
    "0.74.5: проверка совместимости, единое удержание маршрута NPC, защита от устаревших подтверждений и инструкция совместного тестирования.\n"
    "0.74.6: остановка интерфейса до штатного выхода и независимый журнал этапов завершения движка.\n"
    "0.74.7: штатное завершение активного уровня, остановка фоновых задач до файловой системы, расширенная диагностика.\n",encoding="utf-8")
# The current instructions override legacy instructions retained in historical overlays.
entry = """NATIVE ENTRY ONLY / ЕДИНСТВЕННЫЙ ЗАПУСК
Start bin/xrEngine.exe -> Cooperative / Кооператив. The public CST_LAUNCHER.exe is retired.
Keep bin/cst_launcher.exe and bin/cst_coop_menu.exe: they are internal services.
Do not start a separate local game in each profile.
No automated build without an explicit request; use manual CI only when approved.
Historical sections below are not current installation instructions.

"""
for doc in (new, p):
    doc.write_text(entry + doc.read_text(encoding="utf-8"), encoding="utf-8")
copyfile("ci/CAMPAIGN_STABILIZATION_0660.md","ci-runtime/CAMPAIGN_STABILIZATION_0660.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/MULTIPLAYER_PLAYTEST_0670.md","ci-runtime/MULTIPLAYER_PLAYTEST_0670.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
copyfile("ci/COOPERATIVE_STABILIZATION_0745.md","ci-runtime/COOPERATIVE_STABILIZATION_0745.md")
copyfile("ci/ENGINE_LIFECYCLE_0747.md","ci-runtime/ENGINE_LIFECYCLE_0747.md")
copyfile("ci/NATIVE_SEAMLESS_TRANSITION_0748.md","ci-runtime/NATIVE_SEAMLESS_TRANSITION_0748.md")
copyfile("ci/SHARED_NPC_BEHAVIOR_0749.md","ci-runtime/SHARED_NPC_BEHAVIOR_0749.md")
copyfile("ci/NATIVE_NPC_ANIMATION_0750.md","ci-runtime/NATIVE_NPC_ANIMATION_0750.md")
copyfile("ci/NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md","ci-runtime/NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md")
copyfile("ci/NATIVE_NPC_ACTIVITY_0752.md","ci-runtime/NATIVE_NPC_ACTIVITY_0752.md")
copyfile("ci/NATIVE_NPC_ATTACHMENTS_0753.md","ci-runtime/NATIVE_NPC_ATTACHMENTS_0753.md")
copyfile("ci/NATIVE_NPC_AUDIO_0754.md","ci-runtime/NATIVE_NPC_AUDIO_0754.md")
copyfile("ci/UNIFIED_NPC_AUTHORITY_0760.md","ci-runtime/UNIFIED_NPC_AUTHORITY_0760.md")
copyfile("ci/UNIFIED_NPC_STATE_MACHINE_0761.md","ci-runtime/UNIFIED_NPC_STATE_MACHINE_0761.md")
copyfile("ci/UNIFIED_NPC_LIFECYCLE_0762.md","ci-runtime/UNIFIED_NPC_LIFECYCLE_0762.md")
copyfile("ci/NATIVE_CLEAR_SKY_MENU_0763.md","ci-runtime/NATIVE_CLEAR_SKY_MENU_0763.md")
copyfile("ci/NATIVE_MULTIPLAYER_LOBBY_0764.md","ci-runtime/NATIVE_MULTIPLAYER_LOBBY_0764.md")
copyfile("ci/NATIVE_MENU_REPAIR_0765.md","ci-runtime/NATIVE_MENU_REPAIR_0765.md")
copyfile("ci/NPC_BEHAVIOR_STABILIZATION_0766.md","ci-runtime/NPC_BEHAVIOR_STABILIZATION_0766.md")
copyfile("ci/NATIVE_PLAYER_EQUIPMENT_FIX_0767.md","ci-runtime/NATIVE_PLAYER_EQUIPMENT_FIX_0767.md")
copyfile("ci/SHARED_QUEST_EXECUTION_0768.md","ci-runtime/SHARED_QUEST_EXECUTION_0768.md")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.8: guarded existing main-story root completion, no cascading unfinished objectives, fresh two-reply proof and local journal divergence diagnostics. See SHARED_QUEST_EXECUTION_0768.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.7: selected visible native item section in bounded player presentation, local world mesh and hand-bone visual, hide/switch/retirement cleanup. See NATIVE_PLAYER_EQUIPMENT_FIX_0767.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.6: stationary activity evidence takes priority over stale gait, current-vertex parking with explicit Stand, native movement update and loop recovery, rest diagnostics. See NPC_BEHAVIOR_STABILIZATION_0766.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.5: native menu repair, XML-aware top-down row order, original uniform text rows, simple selection marker, no magnifier overlap or nested table cells. See NATIVE_MENU_REPAIR_0765.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.4: native lobby and saved-server columns, adaptive narrow layout, localized labels, live readiness summary and existing connection actions. See NATIVE_MULTIPLAYER_LOBBY_0764.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.3: original Clear Sky scroll list, font/color, magnifier and wheel sound for cooperative pages; Russian static labels when native locale detected. See NATIVE_CLEAR_SKY_MENU_0763.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.2: native loaded instance serial, identity re-confirmation on reuse, spawn-profile confirmation and lifecycle diagnostics. Absence never authorizes spawn or deletion. See UNIFIED_NPC_LIFECYCLE_0762.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.1: per-NPC semantic state plan, common route/rest and presentation gates, observed state transitions and snapshot diagnostics. See UNIFIED_NPC_STATE_MACHINE_0761.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.76.0: unified ordinary NPC route/rest decision authority, guarded planner suspension while preserving native movement and schedule updates, visual-only authority separation. See UNIFIED_NPC_AUTHORITY_0760.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.75.4: native NPC sound observation, local registered clip matching, one-shot deduplication and spatial presentation without AI sound events. Script-only sounds remain separate. See NATIVE_NPC_AUDIO_0754.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.75.3: bounded native attached-prop observations and visual-only missing accessories, local configured bones and offsets, lifetime and duplicate checks. Not shared inventory. See NATIVE_NPC_ATTACHMENTS_0753.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.75.2: stationary NPC activity motion families, independent visual confirmation for host script-control observations, guarded native playback and activity diagnostics. Props, audio and actual script actions remain separate. See NATIVE_NPC_ACTIVITY_0752.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.75.1: release-compatible native motion lookup, optional normalized phase, bounded phase convergence and eligible finite resting transitions. Full scripted NPC synchronization remains pending. See NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.75.0: selected looping native rest animation names, two-snapshot confirmation, matching local model and revocable visual playback. No Lua replay, root motion or general scripted action synchronization. See NATIVE_NPC_ANIMATION_0750.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.74.9: guest dialogue hold for verified ordinary NPCs, aligned idle fallback, separate short guest lease. Scripted campfire animations and full dialogue authority remain unimplemented. See SHARED_NPC_BEHAVIOR_0749.md.\n")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.74.8 Native Seamless Transition, phase 1: guarded same-process private locator transitions, three profiles, cache refresh and rollback regression. The production lobby still uses the validated 0.74.7 process handoff. See NATIVE_SEAMLESS_TRANSITION_0748.md.\n")
# Both HUD render entry points share one allocator. A successful level start
# or simulator restart grants eligibility; a ready-looking frame cannot.
copyfile("ci/cst_hud_world.hpp",root/"cst_hud_world.hpp")
edit(root/"Level.h",'#include "xrEngine/IGame_Level.h"',
    '#include "cst_hud_world.hpp"\n#include "xrEngine/IGame_Level.h"')
edit(root/"Level.h","    bool game_configured = false;",
    "    CstHudWorld cst_hud_world;\n    bool game_configured = false;")
edit(root/"Level_start.cpp","    net_start_result_total = TRUE;",
    "    cst_hud_world.begin_load();\n    net_start_result_total = TRUE;")
edit(root/"Level_start.cpp","    return true;\n}\n\nvoid CLevel::InitializeClientGame",
    "    cst_hud_world.finish_load();\n    return true;\n}\n\nvoid CLevel::InitializeClientGame")
edit(root/"Level_network.cpp","void CLevel::net_Stop()\n{",
    "void CLevel::net_Stop()\n{\n    cst_hud_world.stop();\n    cst_release_hud();")
edit(root/"GamePersistent.cpp","void CGamePersistent::OnAppEnd()\n{",
    "void CGamePersistent::OnAppEnd()\n{\n    CstHudWorld::end_app();\n    cst_release_hud();")
edit(root/"Level.cpp","void cst_before_quick_load() {",
    '''void cst_release_hud(){
#if defined(XR_PLATFORM_WINDOWS) && defined(_WIN64)
    cst_engine::hook.release_hud();
#endif
}
void cst_before_quick_load() {''')
edit(root/"Level.cpp","CLevel::~CLevel()\n{","CLevel::~CLevel()\n{\n    cst_hud_world.stop();")
edit(root/"GamePersistent.cpp","        cst_before_quick_load();",
    "        Level().cst_hud_world.begin_reload();\n        cst_before_quick_load();")
edit(root/"GamePersistent.cpp","        game->restart_simulator(saved_name);",
    "        game->restart_simulator(saved_name);\n        Level().cst_hud_world.finish_reload();\n        Msg(\"[CST reload] simulator restart returned; waiting for normal ready gate\");")
edit(hook,'    void native_draw(){\n        if(Device.IsAnselActive||!pSettings||!pSettings->section_exist("hud_font_medium"))return;\n        if(!font)font.reset(new CGameFont("hud_font_medium"));',
    '''    bool cst_hud_frame_live=false;
    void release_hud(){
        cst_hud_frame_live=false;
        font.reset();
    }
    bool acquire_hud_font(){
        if(!cst_hud_frame_live||!g_pGameLevel||!Level().cst_hud_world.ready()||
           !cst_runtime::world_ready()||Device.IsAnselActive||!GEnv.Render||
           !pSettings||!pSettings->section_exist("hud_font_medium"))return false;
        if(!font)font.reset(new CGameFont("hud_font_medium"));
        return true;
    }
    void native_draw(){
        if(!acquire_hud_font())return;''')
edit(hook,'''        if(!font){
            if(!pSettings||!pSettings->section_exist("hud_font_medium"))return;
            font.reset(new CGameFont("hud_font_medium"));
        }''','        if(!acquire_hud_font())return;')
edit(hook,'    void shutdown() {',
    '''    void shutdown() {
        release_hud();
        cst_shutdown::write("CST HUD disabled before shutdown");''')
edit(hook,'    void before_quick_load() {',
    '    void before_quick_load() {\n        cst_runtime::world_ready()=false;\n        release_hud();\n        Msg("[CST reload] begin: invalidate old world before object removal");')
edit(hook,'#include "cst_npc_binding.hpp"',
    '#include "xrCore/cst_shutdown_trace.hpp"\n#include "cst_npc_binding.hpp"')
edit(hook,'cst_runtime::world_ready()=(gate==0);',
    '''cst_runtime::world_ready()=(gate==0);
        cst_hud_frame_live=(gate==0)&&level.cst_hud_world.ready();
        if(!cst_hud_frame_live)font.reset();
        if(level.cst_hud_world.replication_blocked()){
            cst_runtime::world_ready()=false;
            return;
        }''')
# In the pinned engine a throttled level-path retry set the shared pending
# flag without queuing a delegate. Only successful submission has a callback.
builder=root/"level_path_builder.h"
copyfile("ci/cst_level_path_retry.hpp",root/"cst_level_path_retry.hpp")
edit(builder,'#include "level_path_manager.h"','#include "level_path_manager.h"\n#include "cst_level_path_retry.hpp"')
edit(builder,"    u32 m_last_fail_time;","    CstLevelPathRetry m_retry;")
edit(builder,": inherited(object), m_last_fail_time(0), m_use_delay_after_fail(true)",
     ": inherited(object), m_use_delay_after_fail(true)")
edit(builder,"m_use_delay_after_fail = value;","m_use_delay_after_fail = value; if(!value)m_retry.clear();")
edit(builder,'''        m_object->m_wait_for_distributed_computation = true;
        if (Device.dwTimeGlobal < m_last_fail_time + time_to_wait_after_fail)
            return;

        Device.seqParallel.push_back(fastdelegate::FastDelegate0<>(this, &CLevelPathBuilder::process));''',
    '''        m_retry.enqueue(Device.dwTimeGlobal,time_to_wait_after_fail,m_object->m_wait_for_distributed_computation,[this]{
            Device.seqParallel.push_back(fastdelegate::FastDelegate0<>(this, &CLevelPathBuilder::process));
        });''')
edit(builder,"m_last_fail_time = Device.dwTimeGlobal;","m_retry.failed(Device.dwTimeGlobal);")
edit(builder,"        m_object->level_path().select_intermediate_vertex();",
     "        m_retry.clear();\n        m_object->level_path().select_intermediate_vertex();")
edit(builder,'''        if (Device.dwTimeGlobal < m_last_fail_time + time_to_wait_after_fail)
            return;

        m_object->build_level_path();''',"        m_object->build_level_path();")
# Completion covers both the graph search and its nested detail path.
# Synchronous process_impl calls never need to clear a queued-job flag.
edit(builder,"        m_object->m_wait_for_distributed_computation = false;\n        m_object->level_path().build_path",
    "        m_object->level_path().build_path")
edit(builder,"        m_object->build_level_path();","        m_object->build_level_path();\n        m_object->m_wait_for_distributed_computation = false;")
detail_builder=root/"detail_path_builder.h"
edit(detail_builder,"        if (separate_computing)\n            m_object->m_wait_for_distributed_computation = false;\n\n","")
edit(detail_builder,"            m_object->m_path_state = CMovementManager::ePathStatePathVerification;","            m_object->m_path_state = CMovementManager::ePathStatePathVerification;\n\n        if (separate_computing)\n            m_object->m_wait_for_distributed_computation = false;")
# A valid host graph goal must not require a valid *old* local goal.
# The existing expire path validates the saved local vertex before restoring.
follow=root/"cst_npc_follow.inc"
edit(follow,'''    if (!ai().level_graph().valid_vertex_id(m_cst_local_vertex) ||
        !restrictions().accessible(m_cst_local_vertex))
        return false;''',
    '''    if (!ai().level_graph().valid_vertex_id(m_cst_local_vertex) ||
        !restrictions().accessible(m_cst_local_vertex))
        m_cst_local_vertex=u32(-1); // no stale destination to restore''')
# Keep all local movement/script/graph guards and report the exact
# reason that an otherwise confirmed host goal was deferred.
edit(follow,'''    if (!enabled() || m_path_type != MovementManager::ePathTypeLevelPath ||
        wait_for_distributed_computation() || !object().cst_can_follow() ||
        !ai().level_graph().valid_vertex_id(vertex) || !restrictions().accessible(vertex))
        return false;''',
    '''    m_cst_pending_vertex=u32(-1);
    const bool building=wait_for_distributed_computation();
    const char* reason=nullptr;
    if(!enabled())reason="disabled";
    else if(m_path_type!=MovementManager::ePathTypeLevelPath)reason="path_type";
    else if(!exact&&building)reason="distributed_pending";
    else if(!object().cst_can_follow())reason="native_guard";
    else if(!ai().get_level_graph()||!ai().level_graph().valid_vertex_id(vertex))reason="invalid_vertex";
    else if(!restrictions().accessible(vertex))reason="inaccessible";
    if(reason){
        // Bounded across all NPCs, not one unbounded line per snapshot.
        static u32 last_report=0;
        const u32 now=Device.dwTimeGlobal;
        if(!last_report||now-last_report>=1000){
            last_report=now;
            Msg("[CST NPC route reject] native=%u vertex=%u reason=%s",
                unsigned(object().ID()),unsigned(vertex),reason);
        }
        return false;
    }''')
# NPC Position Reconciliation: the graph vertex alone is not the host
# destination. Feed an accessible exact point to the native detail path.
# Never move an object directly or bypass restrictions/collision handling.
move_header=root/"movement_manager.h"
move_source=root/"movement_manager.cpp"
# Build 83: the follow implementation is included at the end of this TU.
# The precise-goal helper is used earlier in update_path, so declare it
# through the same guarded header before any function definitions.
edit(move_source,'#include "movement_manager.h"',
    '#include "movement_manager.h"\n#include "cst_ai_authority.hpp"')
edit(move_header,'    bool cst_follow(u32 vertex);',
    '    bool cst_follow(u32 vertex,const Fvector* exact=nullptr);')
edit(move_header,'    u64 m_cst_epoch=0;',
    '''    u64 m_cst_epoch=0;
    bool m_cst_exact=false,m_cst_saved_detail=false;
    u32 m_cst_pending_vertex=u32(-1),m_cst_pending_until=0;
    u64 m_cst_pending_epoch=0;
    Fvector m_cst_pending_goal{};
    Fvector m_cst_goal{},m_cst_local_detail{};''')
edit(follow,'bool CMovementManager::cst_follow(u32 vertex)',
    'bool CMovementManager::cst_follow(u32 vertex,const Fvector* exact)')
edit(follow,'    else if(!restrictions().accessible(vertex))reason="inaccessible";',
    '''    else if(!restrictions().accessible(vertex))reason="inaccessible";
    else if(exact&&(!std::isfinite(exact->x)||!std::isfinite(exact->y)||!std::isfinite(exact->z)||
        !ai().level_graph().inside(vertex,*exact)||!restrictions().accessible(*exact)))reason="inaccessible_exact";''')
edit(follow,'''    if (m_cst_vertex == u32(-1))
        m_cst_local_vertex = level_dest_vertex_id();''',
    '''    if(building){
        // An identical live request only renews its observation. A new point
        // must wait until the native builder no longer owns the path.
        const auto now=Device.dwTimeGlobal;
        const auto epoch=cst_ai_authority::current();
        const auto deadline=now+cst_ai_authority::route_lease_ms;
        if(m_path_type==MovementManager::ePathTypeLevelPath&&m_cst_vertex==vertex&&m_cst_exact&&
           (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&cst_ai_authority::time_valid(m_cst_until,now)&&
           !cst_ai_authority::precise_goal_changed(exact->x-m_cst_goal.x,
               exact->y-m_cst_goal.y,exact->z-m_cst_goal.z)&&
           ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal)){
            // Sub-10cm jitter must not invalidate an in-flight native
            // builder. Keep the last checked point until a real change.
            m_cst_epoch=epoch;m_cst_until=deadline;
            return true;
        }
        m_cst_pending_vertex=vertex;m_cst_pending_goal=*exact;
        m_cst_pending_epoch=epoch;m_cst_pending_until=deadline;
        // A small same-cell change may finish the existing native path
        // calculation before the newer checked target is installed.
        // Keep only the original deadline, never extend the old goal.
        const bool retain=m_path_type==MovementManager::ePathTypeLevelPath&&
            m_cst_vertex==vertex&&m_cst_exact&&
            (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&
            cst_ai_authority::time_valid(m_cst_until,now)&&
            cst_ai_authority::position_aligned(exact->x-m_cst_goal.x,
                exact->y-m_cst_goal.y,exact->z-m_cst_goal.z,false)&&
            ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal);
        if(retain)m_cst_epoch=epoch;
        else m_cst_until=now;
        return false;
    }
    if (m_cst_vertex == u32(-1)||m_path_type!=MovementManager::ePathTypeLevelPath||
        level_dest_vertex_id()!=m_cst_vertex){
        m_cst_local_vertex = level_dest_vertex_id();
        m_cst_local_detail=detail().dest_position();
        m_cst_saved_detail=true;
    }''')
edit(follow,'    m_cst_vertex = vertex;',
    '''    m_cst_vertex = vertex;
    m_cst_exact=exact!=nullptr;
    if(exact)m_cst_goal=*exact;''')
edit(move_source,'''    if (!enabled() || wait_for_distributed_computation())
        return;

    START_PROFILE("Build Path::update")''',
    '''    if (!enabled() || wait_for_distributed_computation())
        return;

    // Local movement code can update the detail target between snapshots.
    // Reassert the precise host point only under a live, checked route.
    if(m_cst_exact&&cst_follow_active()){
        const auto& at=object().Position();
        if(object().ai_location().level_vertex_id()==m_cst_vertex&&
           cst_ai_authority::position_aligned(at.x-m_cst_goal.x,at.y-m_cst_goal.y,at.z-m_cst_goal.z,true)){
            // The stalker movement update already selects Stand for this
            // reached host point. Do not construct a path to itself.
            return;
        }
        const auto& graph=ai().level_graph();
        if(graph.inside(m_cst_vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal)){
            const auto& old=detail().dest_position();
            if(!restrictions().accessible(old)||cst_ai_authority::precise_goal_changed(
                old.x-m_cst_goal.x,old.y-m_cst_goal.y,old.z-m_cst_goal.z)){
                detail().set_dest_position(m_cst_goal);
                m_path_actuality=false;
            }
        }else{
            cst_cancel_follow();
        }
    }

    START_PROFILE("Build Path::update")''')
edit(follow,'    m_cst_epoch = 0;',
    '''    m_cst_epoch = 0;
    m_cst_exact=false;
    const bool saved_detail=m_cst_saved_detail;
    m_cst_saved_detail=false;''')
edit(follow,'''        level_path().set_dest_vertex(m_cst_local_vertex);
        m_path_actuality = false;''',
    '''        level_path().set_dest_vertex(m_cst_local_vertex);
        const auto& graph=ai().level_graph();
        if(saved_detail&&graph.inside(m_cst_local_vertex,m_cst_local_detail)&&
            restrictions().accessible(m_cst_local_detail))
            detail().set_dest_position(m_cst_local_detail);
        else{
            const auto center=graph.vertex_position(m_cst_local_vertex);
            if(restrictions().accessible(center))detail().set_dest_position(center);
        }
        m_path_actuality = false;''')
# A newly initialized movement manager cannot retain a previous actor's goal.
edit(move_source,'    m_cst_vertex=u32(-1);\n    m_path_type = ePathTypeNoPath;',
    '    m_cst_vertex=u32(-1);\n    m_cst_exact=false;m_cst_saved_detail=false;m_cst_pending_vertex=u32(-1);\n    m_path_type = ePathTypeNoPath;')
# Only the confirmed ordinary-human path uses the host's precise target.
# The earlier script/dialogue path remains unchanged.
edit(hook,'''                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,goal)&&
                        npc->movement().cst_follow(vertex)){
                        ++routed;++managed_routed;''',
    '''                    if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,goal)&&
                        npc->movement().cst_follow(vertex,&goal)){
                        ++routed;++managed_routed;''')
# Report the actual observed position error for confirmed ordinary NPCs.
edit(hook,'                const auto authority=plan->mode;',
    '''                const auto authority=plan->mode;
                const float cst_dx=here.x-host.x,cst_dy=here.y-host.y,cst_dz=here.z-host.z;
                const float cst_error=std::sqrt(cst_dx*cst_dx+cst_dy*cst_dy+cst_dz*cst_dz);
                if(std::isfinite(cst_error)){
                    ++cst_position_count;cst_position_sum+=cst_error;
                    if(cst_error>=.25f)++cst_position_outside;
                    if(cst_error>=2.f)++cst_position_far;
                    if(cst_error>cst_position_max){
                        cst_position_max=cst_error;
                        cst_position_host=match.host_id;cst_position_local=match.local_id;
                        cst_position_mode=unsigned(authority);
                        cst_position_dx=cst_dx;cst_position_dy=cst_dy;cst_position_dz=cst_dz;
                    }
                }''')
# Animation Authority: the stock track-update condition only knows about
# global/head/torso/legs/script pairs. CST owns an additional pair.
edit(manager_update,'''    if (!need_update())
        return;

    m_skeleton_animated->UpdateTracks();''',
    '''    if (!cst_rest_animation::tracks_required(need_update(),m_cst_rest_playing))
        return;

    m_skeleton_animated->UpdateTracks();''')
# If the native animation update throws, discard the CST grant as well.
edit(manager_update,'''        /* avo: prevent game from crashing */
        head().reset();''',
    '''        /* avo: prevent game from crashing */
        cst_rest_reset();
        head().reset();''')
# Spawn & Despawn Authority: keep creation receipts across a temporary
# missing remote census, but discard authorization windows immediately.
edit(root/"cst_entity_engine.inc",'    if(generation!=request.gen||authority!=request.remote.owner){',
    '    if(generation!=request.gen||(request.remote.owner&&authority!=request.remote.owner)){')
edit(root/"cst_entity_engine.inc",'    if(!request.remote.owner){tracker.clear();return 0;}',
    '    if(!request.remote.owner){tracker.invalidate();return 0;}')
edit(root/"cst_entity_engine.inc",'    const auto decisions=tracker.update(local,request.remote,keys);',
    '''    const auto decisions=tracker.update(local,request.remote,keys);
    for(const auto& key:decisions.retire_humans){
        const auto found=owned.find(key);
        if(found!=owned.end())
            Msg("[CST entity lifecycle] human retirement deferred name=%s native=%u reason=inventory_script_ownership",
                found->second.name.c_str(),unsigned(found->second.id));
    }''')
# Even if a future planner erroneously puts a human in withdraw, the
# native release path has an independent explicit type guard.
edit(root/"cst_entity_engine.inc",'        if(!o||o!=it->second.address||!cst_zone_free(m)||',
    '        if(!o||o!=it->second.address||smart_cast<CSE_ALifeHumanStalker*>(o)||!cst_zone_free(m)||')
edit(root/"cst_entity_engine.inc",'        manager.release(o,true);owned.erase(it);tracker.mark_withdrawn(key);return 1;',
    '''        Msg("[CST entity lifecycle] withdrawing owned offline replica name=%s native=%u",
            it->second.name.c_str(),unsigned(it->second.id));
        manager.release(o,true);owned.erase(it);tracker.mark_withdrawn(key);return 1;''')
# Unified A-Life Authority: live NPC and offline scheduler operations
# must belong to the same currently verified host and loaded level.
edit(hook,'    cst_native::Gate native_gate;',
    '    cst_ai_authority::SessionAuthority unified_authority;\n    cst_native::Gate native_gate;')
edit(hook,'cst_zone::mailbox.configure(role,map,role==1&&zone_reconcile,snapshot,role==1&&zone_reconcile&&native_npc&&entity_replication);',
    '''const bool unified_offline=role==1&&native_npc&&zone_reconcile&&
            cst_runtime::controller().managed()&&cst_profile_verified()&&
            unified_authority.allows_offline(snapshot.owner,snapshot.census.scope,
                cst_ai_authority::SessionAuthority::Clock::now())&&
            snapshot.census.scope==map;
        cst_zone::mailbox.configure(role,map,unified_offline,snapshot,
            unified_offline&&entity_replication,unified_authority.deadline());''')
# A scheduler request cannot outlive the live observation, even when the
# render thread stalls. Read-only capture remains independent.
authority_mail=root/"cst_zone_mailbox.hpp"
edit(authority_mail,'    Clock::time_point refreshed{},captured{};',
    '    Clock::time_point refreshed{},captured{},authority_deadline{};')
edit(authority_mail,'bool enabled,const Snapshot& snap,bool entity_enabled=false){',
    'bool enabled,const Snapshot& snap,bool entity_enabled=false,Clock::time_point deadline=(Clock::time_point::max)()){')
edit(authority_mail,'role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;',
    'role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;authority_deadline=deadline;')
edit(authority_mail,'std::string map;Snapshot remote;bool entities=false;};',
    'std::string map;Snapshot remote;bool entities=false;Clock::time_point authority_deadline{};};')
edit(authority_mail,'        return {role,reconcile,generation,map,remote,entities};',
    '''        if(reconcile&&now>authority_deadline)return {};
        return {role,reconcile,generation,map,remote,entities,authority_deadline};''')
edit(authority_mail,'reconcile==r.reconcile&&entities==r.entities&&Clock::now()',
    'reconcile==r.reconcile&&entities==r.entities&&(!r.reconcile||(Clock::now()<=authority_deadline&&Clock::now()<=r.authority_deadline))&&Clock::now()')
# Test the generated native mailbox header using only standard C++ types.
# Keep the source in the repo; the overlay already generated census.hpp.
copyfile("ci/authority_mailbox_test.cpp","tests/authority_mailbox_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_authority_mailbox_test tests/authority_mailbox_test.cpp)\nadd_test(NAME authority_mailbox COMMAND cst_authority_mailbox_test)\n")
# Consume a distinct accepted snapshot on this frame. Duplicate network
# reads still run through the native revision gate and cannot confirm an NPC.
edit(hook,"            if(replica.apply(snapshot.data(),map,changes)) {",
    "            const auto prior_revision=replica.revision;\n            if(replica.apply(snapshot.data(),map,changes)) {")
edit(hook,"                if(npc_tracks.update(replica,seconds(now)))",
    "                if(replica.revision!=prior_revision)npc_scan=now;\n                if(npc_tracks.update(replica,seconds(now)))")
edit(hook,"        const auto admission=unified_authority.accept",
    "        const auto observed_at=cst_ai_authority::SessionAuthority::Clock::now();\n        const auto reason=unified_authority.admission_reason(replica.owner,map,observed_at);\n        const auto admission=unified_authority.accept")
edit(hook,"unified_authority.accept(replica.owner,replica.revision,map)","unified_authority.accept(replica.owner,replica.revision,map,observed_at)")
edit(hook,'[CST A-Life authority] owner=%u map=%s live_revision=%llu",',
    '[CST A-Life authority] owner=%u map=%s live_revision=%llu reason=%s",')
edit(hook,"replica.owner,map,static_cast<unsigned long long>(replica.revision));",
    "replica.owner,map,static_cast<unsigned long long>(replica.revision),reason);")
edit(hook,"if(n<=0) {replica.clear();clear_npc();return;}",
    '''if(n<=0) {
                if(replica.owner)Msg("[CST A-Life authority] cleared reason=world_unavailable");
                replica.clear();clear_npc();return;
            }''')
edit(hook,"else {if(unified_authority.clear())cst_zone::mailbox.reset();cst_spawn_profile",
    '''else {if(unified_authority.clear()){
                Msg("[CST A-Life authority] cleared reason=empty_world");cst_zone::mailbox.reset();
            }cst_spawn_profile''')
# The exact-point API is used only for confirmed ordinary humans. A
# suspended local game/patrol/no-path request stays in the stalker's target
# parameters. The current frame and native level/detail paths follow the lease.
edit(hook,"                       npc->movement().cst_follow(vertex)){",
    "                       npc->movement().cst_follow(vertex,&at)){")
edit(follow,'    else if(m_path_type!=MovementManager::ePathTypeLevelPath)reason="path_type";',
    '''    else if(m_path_type!=MovementManager::ePathTypeLevelPath&&
        !(exact&&(m_path_type==MovementManager::ePathTypeNoPath||
           m_path_type==MovementManager::ePathTypePatrolPath||
           m_path_type==MovementManager::ePathTypeGamePath)))reason="path_type";''')
edit(move_header,"    Fvector m_cst_goal{},m_cst_local_detail{};",
    "    EPathType m_cst_local_path{};\n    Fvector m_cst_goal{},m_cst_local_detail{};")
edit(move_header,"    void cst_cancel_follow();",
    "    const Fvector* cst_exact_goal() const;\n    void cst_cancel_follow();")
edit(follow,"        m_cst_local_vertex = level_dest_vertex_id();",
    "        m_cst_local_path=m_path_type;\n        m_cst_local_vertex = level_dest_vertex_id();")
edit(follow,"    if(exact)m_cst_goal=*exact;",
    '''    if(exact){
        m_cst_goal=*exact;
        set_path_type(MovementManager::ePathTypeLevelPath);
    }''')
# Keep the entire lease implementation in the native include so the route
# regression can execute the same acquisition, validity and release paths.
old_active='''bool CMovementManager::cst_follow_active() const{
    return m_cst_vertex!=u32(-1)&&cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)&&
        m_path_type==ePathTypeLevelPath&&enabled()&&object().cst_can_follow()&&
        ai().get_level_graph()&&ai().level_graph().valid_vertex_id(m_cst_vertex)&&restrictions().accessible(m_cst_vertex);
}'''
edit(move_source,old_active,"")
edit(follow,"void CMovementManager::cst_expire_follow()",
    '''bool CMovementManager::cst_follow_active() const{
    if(m_cst_vertex==u32(-1)||!cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal)||
       m_path_type!=MovementManager::ePathTypeLevelPath||!enabled()||!object().cst_can_follow())return false;
    const auto* graph=ai().get_level_graph();
    return graph&&graph->valid_vertex_id(m_cst_vertex)&&restrictions().accessible(m_cst_vertex)&&
        (!m_cst_exact||(graph->inside(m_cst_vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal)));
}

void CMovementManager::cst_expire_follow()''')
edit(follow,'''    if (cst_ai_authority::valid(m_cst_epoch,m_cst_until,Device.dwTimeGlobal) && m_path_type==MovementManager::ePathTypeLevelPath &&
        object().cst_can_follow() && restrictions().accessible(m_cst_vertex)) return;''',
    "    if(cst_follow_active())return;")
edit(follow,"void CMovementManager::cst_cancel_follow()",
    '''const Fvector* CMovementManager::cst_exact_goal() const
{
    return m_cst_exact&&cst_follow_active()?&m_cst_goal:nullptr;
}

void CMovementManager::cst_cancel_follow()''')
edit(follow,"    if (m_cst_vertex == u32(-1)) return;",
    '''    if(wait_for_distributed_computation())return;
    if(m_cst_pending_vertex!=u32(-1)){
        const auto vertex=m_cst_pending_vertex;
        m_cst_pending_vertex=u32(-1);
        if(cst_ai_authority::valid(m_cst_pending_epoch,m_cst_pending_until,Device.dwTimeGlobal)&&
           cst_follow(vertex,&m_cst_pending_goal))
            m_cst_until=m_cst_pending_until; // expiry belongs to the original observation
    }
    if (m_cst_vertex == u32(-1)) return;''')
edit(follow,"    m_cst_until=Device.dwTimeGlobal;","    m_cst_pending_vertex=u32(-1);\n    m_cst_until=Device.dwTimeGlobal;")
edit(move_source,"    m_cst_local_vertex=level_vertex_id;\n    cst_expire_follow();",
    '''    if(wait_for_distributed_computation()&&m_cst_vertex!=u32(-1)){
        m_cst_local_vertex=level_vertex_id;
        return;
    }
    cst_expire_follow();
    m_cst_local_vertex=level_vertex_id;''')
edit(move_source,"void CMovementManager::on_frame(CPHMovementControl* movement_control, Fvector& dest_position)\n{",
    "void CMovementManager::on_frame(CPHMovementControl* movement_control, Fvector& dest_position)\n{\n    if(m_cst_pending_vertex!=u32(-1)||m_cst_vertex!=u32(-1))cst_expire_follow();")
# If an ordinary stalker originally had a level path without a usable
# destination, releasing ownership must not leave the host point as its goal.
edit(follow,"        m_path_actuality = false;\n    }\n}",
    '''        m_path_actuality = false;
    }else if(restore&&m_cst_local_path==MovementManager::ePathTypeLevelPath&&
        object().cst_can_follow()&&ai().get_level_graph()){
        const auto vertex=object().ai_location().level_vertex_id();
        const auto& at=object().Position();
        const auto& graph=ai().level_graph();
        if(graph.valid_vertex_id(vertex)&&graph.inside(vertex,at)&&
           restrictions().accessible(vertex)&&restrictions().accessible(at)){
            level_path().set_dest_vertex(vertex);
            detail().set_dest_position(at);
            m_path_actuality=false;
        }
    }
    if(restore)set_path_type(m_cst_local_path);
}''')
edit(root/"CustomMonster.cpp","    auto* owner=smart_cast<CInventoryOwner*>(this);\n    return !owner ||",
    '''    if(auto* stalker=smart_cast<CAI_Stalker*>(this)){
        auto& move=stalker->movement();
        if(stalker->wounded()||move.current_params().cover()||move.target_params().cover())return false;
    }
    auto* owner=smart_cast<CInventoryOwner*>(this);
    return !owner ||''')
stalker_move=root/"stalker_movement_manager_base.cpp"
edit(stalker_move,'#include "StdAfx.h"','#include "StdAfx.h"\n#include "cst_ai_authority.hpp"')
edit(stalker_move,"    m_current = m_target;\n    update(m_current);",
    '''    m_current = m_target;
    if(const auto* goal=cst_exact_goal()){
        const auto& at=object().Position();
        const bool reached=cst_ai_authority::position_aligned(at.x-goal->x,at.y-goal->y,at.z-goal->z,true);
        m_current.m_path_type=MovementManager::ePathTypeLevelPath;
        m_current.desired_position(goal);
        if(reached)m_current.m_movement_type=eMovementTypeStand;
        else if(m_current.m_movement_type==eMovementTypeStand)m_current.m_movement_type=eMovementTypeWalk;
    }
    update(m_current);''')
edit(manager,"    bool cst_rest_grant(const std::string& name,unsigned phase);",
    "    bool cst_rest_grant(const std::string& name,unsigned phase);\n    bool cst_rest_continue(const std::string& next);")
edit(hook,"rest_rejected=0, rest_waiting=0;","rest_rejected=0, rest_waiting=0, rest_continued=0;")
edit(hook,'rest_rejected=%u rest_waiting=%u",','rest_rejected=%u rest_waiting=%u rest_continued=%u gap=%llu age_ms=%lld history_reset=%u",')
edit(hook,"rest_braked,rest_granted,rest_rejected,rest_waiting);",
    "rest_braked,rest_granted,rest_rejected,rest_waiting,rest_continued,static_cast<unsigned long long>(confirmed.revision_gap),confirmed.gap_age_ms,unsigned(confirmed.gap_history_cleared));")
edit(hook,"                            }else ++rest_waiting;",
    '''                            }else{
                                ++rest_waiting;
                                if(auto* stalker=smart_cast<CAI_Stalker*>(npc))
                                    if(stalker->animation().cst_rest_continue(host.detail.rest_cycle))++rest_continued;
                            }''',2)

copyfile("ci/native_route_test.cpp","tests/native_route_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_route_test tests/native_route_test.cpp)\nadd_test(NAME native_route_lease COMMAND cst_native_route_test)\n")
# Bound every generated CTest case, without skipping any regression.
with Path("CMakeLists.txt").open("a", encoding="utf-8") as f:
    f.write("\n# CST unattended validation: no indefinitely hanging tests.\nget_property(CST_REGISTERED_TESTS DIRECTORY PROPERTY TESTS)\nif(CST_REGISTERED_TESTS)\n    set_tests_properties(${CST_REGISTERED_TESTS} PROPERTIES TIMEOUT 120)\nendif()\n")
# 0.77.0: release notes and generated validation instructions.
copyfile("ci/NPC_WORLD_STABILIZATION_0770.md","ci-runtime/NPC_WORLD_STABILIZATION_0770.md")
for doc in (new,p):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.77.0: confirmed NPC identity, bounded snapshot freshness, route jitter suppression, seated presentation recovery, and performance recovery without forced background simulation. See NPC_WORLD_STABILIZATION_0770.md. Windows and gameplay acceptance required.\n")
# Native player interaction foundations. Item checks are read-only until
# a native mutation/receipt/recovery path exists; never use the lab ledger.
copyfile("ci/cst_native_transfer.hpp","src/cst_native_transfer.hpp")
edit("src/server.cpp",'#include "cst_actor_registry.hpp"\n#include "cst_player_equipment.hpp"',
    '#include "cst_actor_registry.hpp"\n#include "cst_player_equipment.hpp"\n#include "cst_native_transfer.hpp"')
edit("src/server.cpp",'    cst_actor_registry::Registry actor_registry;',
    '    cst_actor_registry::Registry actor_registry;\n    cst_native_transfer::Book native_give;')
edit("src/server.cpp",'    if(op=="NATIVEINVCHANGES"&&end(in)){',
    "    if(op==\"NATIVEGIVECHECK\"||op==\"NATIVEGIVEREQUEST\"||op==\"NATIVEGIVEDECIDE\"||op==\"NATIVEGIVEINBOX\"||op==\"NATIVEGIVESELECT\"){\n        const auto now=cst_actor_registry::Clock::now();\n        const auto nearby=[&](unsigned from,unsigned to){\n        const auto sender=world.players.find(from),recipient=world.players.find(to);\n        bool close=false;\n        if(sender!=world.players.end()&&recipient!=world.players.end()){\n            const auto& a=sender->second;const auto& b=recipient->second;\n            const auto* sa=world.actor_registry.current(from,now);\n            const auto* sb=world.actor_registry.current(to,now);\n            const double dx=double(a.x)-b.x,dy=double(a.y)-b.y,dz=double(a.z)-b.z;\n            const double d2=dx*dx+dy*dy+dz*dz;\n            close=sa&&sb&&a.level==sa->map&&b.level==sb->map&&a.level==b.level&&\n                now>=a.presence_at&&now>=b.presence_at&&\n                now-a.presence_at<=std::chrono::seconds(3)&&now-b.presence_at<=std::chrono::seconds(3)&&\n                std::isfinite(d2)&&d2<=9.0;\n        }\n            return close;\n        };\n        using cst_native_inventory::number;\n        if(op==\"NATIVEGIVEINBOX\"){\n            if(!end(in))return \"ERR native_give_request\";\n            return world.native_give.inbox(world.actor_registry,id,nearby,now);\n        }\n        if(op==\"NATIVEGIVEDECIDE\"){\n            unsigned from=0;uint64_t binding=0,nonce=0;std::string action;\n            if(!number(in,from,4294967295ULL)||!number(in,binding,cst_actor_registry::max_incarnation)||\n               !number(in,nonce,cst_actor_registry::max_incarnation)||!(in>>action)||!end(in))\n                return \"ERR native_give_request\";\n            return world.native_give.decide(world.actor_registry,id,from,binding,nonce,action,nearby,now);\n        }\n        if(op==\"NATIVEGIVESELECT\"){\n            cst_give_client::Selection selection;uint64_t nonce=0;\n            if(!cst_give_client::read_selection(in,selection)||\n               !number(in,nonce,cst_actor_registry::max_incarnation)||!nonce||!end(in))\n                return \"ERR native_give_request\";\n            const auto* actor=world.actor_registry.current(id,now);\n            const auto* source=world.actor_registry.inventory_record(id,now);\n            if(!actor||!actor->alive||actor->native!=selection.native||actor->map!=selection.map||!source)\n                return \"ERR native_give_identity\";\n            const auto item=source->snapshot.items.find(selection.item);\n            if(item==source->snapshot.items.end()||!(item->second==selection.observation))\n                return \"ERR native_give_item_changed\";\n            return world.native_give.request(world.actor_registry,\n                {id,selection.target,selection.item,actor->binding,selection.binding,source->revision,nonce},nearby,now);\n        }\n        unsigned target=0,item=0;uint64_t sender_binding=0,target_binding=0,revision=0,nonce=0;\n        if(!number(in,target,4294967295ULL)||!number(in,sender_binding,cst_actor_registry::max_incarnation)||\n           !number(in,target_binding,cst_actor_registry::max_incarnation)||!number(in,revision,UINT64_MAX)||\n           !number(in,item,65534))return \"ERR native_give_request\";\n        if(op==\"NATIVEGIVEREQUEST\"){\n            if(!number(in,nonce,cst_actor_registry::max_incarnation)||!end(in))return \"ERR native_give_request\";\n            return world.native_give.request(world.actor_registry,\n                {id,target,item,sender_binding,target_binding,revision,nonce},nearby,now);\n        }\n        if(!end(in))return \"ERR native_give_request\";\n        return cst_native_transfer::preview(world.actor_registry,id,target,sender_binding,target_binding,revision,item,nearby(id,target),now);\n    }\n    if(op==\"NATIVEINVCHANGES\"&&end(in)){")
for folder in (Path("engine"),root):
    copyfile("ci/cst_peer_contacts.hpp",folder/"cst_peer_contacts.hpp")
    copyfile("ci/cst_player_presence.hpp",folder/"cst_player_presence.hpp")
bullet_h=root/"Level_Bullet_Manager.h"
bullet_cpp=root/"Level_Bullet_Manager.cpp"
edit(bullet_h,"#include \"xrSound/Sound.h\"",
    "#include \"xrSound/Sound.h\"\n#include \"cst_peer_contacts.hpp\"")
edit(bullet_h,"    collide::rq_results m_rq_results;",
    "    collide::rq_results m_rq_results;\n    std::vector<cst_native_player::Contact> m_cst_peer_contacts;\n    u16 m_cst_local_actor=u16(-1);")
edit(bullet_cpp,"#include \"Level_Bullet_Manager.h\"",
    "#include \"Level_Bullet_Manager.h\"\n#include \"xrServer.h\"")
edit(bullet_cpp,"    m_BulletsRendered = m_Bullets;\n    if (g_mt_config.test(mtBullets))",
    "    m_BulletsRendered = m_Bullets;\n    // Main-thread publication before the existing parallel workload.\n    // The worker receives only immutable peer coordinates and lifetime data.\n    m_cst_peer_contacts.clear();m_cst_local_actor=u16(-1);\n    if(IsGameTypeSingle()&&Level().Server&&Level().game_configured){\n        auto* actor=smart_cast<CActor*>(Level().CurrentControlEntity());\n        if(actor&&actor->g_Alive()){\n            m_cst_local_actor=actor->ID();\n            m_cst_peer_contacts=cst_native_player::recognition.contacts(\n                reinterpret_cast<std::uintptr_t>(&Level()),[&](const cst_native_player::Presence& peer){\n                    const auto id=static_cast<u16>(peer.handle.id);\n                    auto* object=Level().Objects.net_Find(id);\n                    return object&&reinterpret_cast<std::uintptr_t>(object)==peer.handle.instance&&\n                        object!=actor&&!object->getDestroy()&&object->getVisible()&&\n                        !Level().Server->ID_to_entity(id)&&Level().Server->CstOwnsPeerId(id,peer.handle.ticket);\n                });\n        }\n    }\n    if (g_mt_config.test(mtBullets))")
edit(bullet_cpp,"    collide::ray_defs RD(start, start_to_target, distance, CDB::OPT_FULL_TEST, collide::rqtBoth);",
    "    // A client-only participant is not an ordinary engine hit target.\n    // Keep stock world/object occlusion first, then consume a local game\n    // contact without sending a native hit event to a reserved peer ID.\n    cst_peer_contacts::Hit peer_contact;\n    const bool peer_hit=m_cst_local_actor!=u16(-1)&&bullet.parent_id==m_cst_local_actor&&\n        cst_peer_contacts::first(m_cst_peer_contacts,{start.x,start.y,start.z},\n            {start_to_target.x,start_to_target.y,start_to_target.z},distance,peer_contact);\n    const float query_range=peer_hit?peer_contact.distance:distance;\n    collide::ray_defs RD(start, start_to_target, query_range, CDB::OPT_FULL_TEST, collide::rqtBoth);")
edit(bullet_cpp,"    if (!result || (data.collide_time == 0.f))\n    {\n        add_bullet_point(",
    "    if (!result || (data.collide_time == 0.f))\n    {\n        if(peer_hit){\n            bullet.bullet_pos.mad(start,start_to_target,peer_contact.distance);\n            bullet.speed=0.f;\n            return false; // normal workload removal; no damage or native object event\n        }\n        add_bullet_point(")
# Native inventory context menu, bounded asynchronous proposal mailbox.
for folder in (Path("src"),Path("engine"),root):
    copyfile("ci/cst_give_client.hpp",folder/"cst_give_client.hpp")
copyfile("ci/cst_give_ui.inc",root/"ui/cst_give_ui.inc")
edit("src/server.cpp",'#include "cst_native_transfer.hpp"',
    '#include "cst_native_transfer.hpp"\n#include "cst_give_client.hpp"')
edit(bridge,'std::string inv_pending,inv_result,inv_scan,native_inv_scan;',
    "std::string inv_pending,inv_result,inv_scan,native_inv_scan;\n// One explicit UI request per connection. Never blocks the game thread.\nstd::string give_pending,give_result;\nuint64_t give_serial=0,give_active=0,give_gen=0;\nunsigned give_self=0;\nbool give_busy=false;\nstd::chrono::steady_clock::time_point give_at{},give_result_at{};\n")
# Prepend the client parser to the translation unit, not an internal namespace.
bridge.write_text('#include "cst_give_client.hpp"\n'+bridge.read_text(encoding="utf-8"),encoding="utf-8")
edit(bridge,'inv_pending.clear();inv_scan.clear();native_inv_scan.clear();inv_busy=false;',
    'inv_pending.clear();inv_scan.clear();native_inv_scan.clear();inv_busy=false;\n    give_pending.clear();give_result.clear();give_active=0;give_busy=false;')
edit(bridge,'            if(!ground_scan.empty()&&self==host){',
    "            {\n                std::string command;\n                uint64_t serial=0,generation=0;\n                unsigned requester=0;\n                {\n                    std::lock_guard<std::mutex> l(data);\n                    if(give_busy&&(give_gen!=inv_generation||give_self!=current_self||hide_pending)){\n                        give_pending.clear();give_result.clear();give_busy=false;give_active=0;\n                    }\n                    if(give_busy&&!give_pending.empty()){\n                        serial=give_active;generation=give_gen;requester=give_self;\n                        if(Clock::now()-give_at>std::chrono::seconds(3)){\n                            give_result=\"ERR native_give_queue_expired\";give_result_at=Clock::now();\n                            give_pending.clear();give_busy=false;\n                        }else command.swap(give_pending);\n                    }\n                }\n                if(!command.empty()){\n                    if(command.rfind(\"NATIVEGIVESELECT \",0)==0)command+=\" \"+std::to_string(serial);\n                    std::string result;\n                    if(!exchange(s.fd,command,result)){report(\"ERROR native give exchange\");return;}\n                    std::lock_guard<std::mutex> l(data);\n                    if(give_active==serial&&give_gen==generation&&generation==inv_generation&&\n                       requester==current_self&&!hide_pending){\n                        give_result=result.size()<=4096?std::move(result):\"ERR native_give_response\";\n                        give_result_at=Clock::now();give_busy=false;\n                    }\n                }\n            }\n            if(!ground_scan.empty()&&self==host){")
edit("src/bridge.h",'CST_API int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample);',
    'CST_API int cst_story_fresh_read(char* output,unsigned capacity,uint64_t* sample);\nCST_API int cst_give_submit(const char* raw,uint64_t* serial);\nCST_API int cst_give_read(uint64_t serial,char* output,unsigned capacity,unsigned* self);')
with bridge.open("a",encoding="utf-8") as f:
    f.write("\n// Explicit, bounded UI requests use the established bridge connection.\nint cst_give_submit(const char* raw,uint64_t* serial){\n    try{\n        if(!raw||!serial)return 0;\n        *serial=0;\n        std::string command(raw);\n        if(!cst_give_client::command(command))return 0;\n        std::lock_guard<std::mutex> l(data);\n        if(stop||!current_self||!current_host||hide_pending||give_busy||\n           give_serial>=cst_give_client::max_identity)return 0;\n        give_pending=std::move(command);give_result.clear();\n        give_gen=inv_generation;give_self=current_self;give_at=Clock::now();\n        give_active=++give_serial;give_busy=true;*serial=give_active;return 1;\n    }catch(...){return 0;}\n}\nint cst_give_read(uint64_t serial,char* output,unsigned capacity,unsigned* self){\n    try{\n        if(!serial||!output||!capacity||!self)return -1;\n        output[0]=0;*self=0;\n        std::lock_guard<std::mutex> l(data);\n        if(stop||!current_self||hide_pending||serial!=give_active||\n           give_gen!=inv_generation||give_self!=current_self)return -1;\n        if(give_busy)return Clock::now()-give_at>std::chrono::seconds(8)?-1:0;\n        if(give_result.empty()||Clock::now()-give_result_at>std::chrono::seconds(5))return -1;\n        const int n=copy_world(give_result,output,capacity);\n        if(n>0){*self=give_self;give_result.clear();give_active=0;}\n        return n;\n    }catch(...){return -1;}\n}\n")
ui_header=root/"ui/UIActorMenu.h"
ui_inventory=root/"ui/UIActorMenuInventory.cpp"
ui_cpp=root/"ui/UIActorMenu.cpp"
ui_action=root/"ui/UIActorMenu_action.cpp"
edit(ui_header,"#include \"xrUICore/Hint/UIHint.h\"",
    "#include \"xrUICore/Hint/UIHint.h\"\n#include \"cst_give_client.hpp\"")
edit(ui_header,"    void ActivatePropertiesBox();",
    "    std::vector<cst_give_client::Selection> m_cst_give_choices;\n    cst_give_client::Row m_cst_give_decision;\n    uint64_t m_cst_give_serial=0;\n    bool m_cst_give_incoming=false;\n    void CstGiveAdd(PIItem item,bool& show);\n    void CstGiveOffer(PIItem item,unsigned index);\n    bool CstGiveInbox();\n    void CstGivePoll();\n    bool CstGiveDecision(bool yes);\n    void CstGiveReset();\n    void ActivatePropertiesBox();")
edit(ui_inventory,"#include \"script_game_object_impl.h\"",
    "#include \"script_game_object_impl.h\"\n#include \"Actor.h\"\n#include \"xrServer.h\"\n#include \"cst_native_player_lifetime.hpp\"\n#include \"cst_player_equipment.hpp\"\n#ifdef _WIN32\n#include <windows.h>\n#endif\n#include \"cst_give_ui.inc\"")
edit(ui_inventory,"        if (m_currMenuMode == mmInventory)\n            PropertiesBoxForDrop(cell_item, item, b_show);",
    "        if (m_currMenuMode == mmInventory)\n        {\n            PropertiesBoxForDrop(cell_item, item, b_show);\n            CstGiveAdd(item,b_show);\n        }")
edit(ui_inventory,"    case INVENTORY_DONATE_ACTION: DonateCurrentItem(cell_item); break;",
    "    case cst_give_inbox_tag: CstGiveInbox(); return;\n    case INVENTORY_DONATE_ACTION: DonateCurrentItem(cell_item); break;")
edit(ui_inventory,"    switch (m_UIPropertiesBox->GetClickedItem()->GetTAG())",
    """    const auto tag=m_UIPropertiesBox->GetClickedItem()->GetTAG();
    if(tag>=cst_give_offer_tag&&tag-cst_give_offer_tag<m_cst_give_choices.size()){
        CstGiveOffer(item,tag-cst_give_offer_tag); return;
    }
    switch (tag)""")
edit(ui_cpp,"void CUIActorMenu::SetMenuMode(EMenuMode mode)\n{",
    "void CUIActorMenu::SetMenuMode(EMenuMode mode)\n{\n    if(mode!=mmInventory||m_currMenuMode!=mmInventory)CstGiveReset();")
edit(ui_cpp,"    if (m_hint_wnd)\n        m_hint_wnd->Update();",
    "    if (m_hint_wnd)\n        m_hint_wnd->Update();\n    CstGivePoll();")
edit(ui_action,"    if (inherited::OnKeyboardAction(dik, keyboard_action))\n        return true;",
    "    if (inherited::OnKeyboardAction(dik, keyboard_action))\n        return true;\n    if(dik==SDL_SCANCODE_F8&&keyboard_action==WINDOW_KEY_PRESSED&&CstGiveInbox())return true;")
edit(ui_action,"void CUIActorMenu::OnMesBoxYes(CUIWindow*, void*)\n{",
    "void CUIActorMenu::OnMesBoxYes(CUIWindow*, void*)\n{\n    if(CstGiveDecision(true))return;")
edit(ui_action,"void CUIActorMenu::OnMesBoxNo(CUIWindow*, void*)\n{",
    "void CUIActorMenu::OnMesBoxNo(CUIWindow*, void*)\n{\n    if(CstGiveDecision(false))return;")
# 0.77.0 native supply delivery. Keep legacy negotiation read-only.
for folder in (Path("src"),Path("engine"),root):
    copyfile("ci/cst_give_delivery.hpp",folder/"cst_give_delivery.hpp")
server=Path("src/server.cpp")
edit(server,'#include "cst_native_transfer.hpp"','#include "cst_native_transfer.hpp"\n#include <random>')
edit(server,"    cst_native_transfer::Book native_give;",'''    cst_native_transfer::Book native_give;
    cst_delivery::Journal<cst_persist::Disk> delivery;
    struct DeliveryPeer {uint64_t binding; cst_actor_registry::Clock::time_point at; bool caught_up; unsigned issued; cst_actor_registry::Clock::time_point issued_at{};};
    std::map<unsigned,DeliveryPeer> delivery_peers;''')
edit(server,"                world.world_archive.attach(world.disk,campaign_id,designated_host);",
    '''                world.world_archive.attach(world.disk,campaign_id,designated_host);
                std::random_device random;
                const auto seed=((uint64_t(random())<<32)|random())&cst_delivery::max_scope;
                world.delivery.attach(world.disk,campaign_id,seed?seed:1);''')
edit(server,"world.actor_registry.remove(id); world.campaign.leave(id);",
    "world.actor_registry.remove(id); world.delivery_peers.erase(id); world.campaign.leave(id);")
edit(server,'    if(op=="NATIVEGIVECHECK"||',Path("ci/cst_give_service.inc").read_text(encoding="utf-8")+
    '    if(op=="NATIVEGIVESELECT2"||op=="NATIVEGIVECHECK"||')
edit(server,"        using cst_native_inventory::number;\n        if(op==\"NATIVEGIVEINBOX\"){",
    '''        using cst_native_inventory::number;
        const auto ready=[&](unsigned pid,uint64_t binding){
            auto it=world.delivery_peers.find(pid);
            return it!=world.delivery_peers.end()&&it->second.binding==binding&&it->second.caught_up&&
                now>=it->second.at&&now-it->second.at<=std::chrono::seconds(4);
        };
        world.native_give.receipts(world.delivery);
        if(op=="NATIVEGIVEINBOX"){''')
edit(server,"return world.native_give.decide(world.actor_registry,id,from,binding,nonce,action,nearby,now);",
    '''return world.native_give.decide_native(world.actor_registry,id,from,binding,nonce,action,nearby,now,
                world.delivery,[&](unsigned who){return world.campaign.player(who);},ready);''')
edit(server,'        if(op=="NATIVEGIVESELECT"){','        if(op=="NATIVEGIVESELECT"||op=="NATIVEGIVESELECT2"){')
edit(server,"if(!cst_give_client::read_selection(in,selection)||",
    'if(!(op=="NATIVEGIVESELECT2"?cst_give_client::read_native_selection(in,selection):cst_give_client::read_selection(in,selection))||')
edit(server,'''            return world.native_give.request(world.actor_registry,
                {id,selection.target,selection.item,actor->binding,selection.binding,source->revision,nonce},nearby,now);''',
    '''            cst_native_transfer::Request request{id,selection.target,selection.item,actor->binding,selection.binding,source->revision,nonce};
            if(op=="NATIVEGIVESELECT2"){
                if(!world.delivery.ready())return "ERR native_give_persistence";
                if(actor->incarnation!=selection.incarnation||!ready(id,actor->binding)||
                   !ready(selection.target,selection.binding))return "ERR native_give_clients_not_ready";
                if(selection.observation.place!=3)return "ERR native_give_equipped"; // eItemPlaceRuck
                request.payload=selection.payload;
            }
            return world.native_give.request(world.actor_registry,request,nearby,now);''')
edit(bridge,'if(command.rfind("NATIVEGIVESELECT ",0)==0)command+=',
    'if(command.rfind("NATIVEGIVESELECT ",0)==0||command.rfind("NATIVEGIVESELECT2 ",0)==0)command+=')
edit(bridge,"std::string inv_pending,inv_result,inv_scan,native_inv_scan;",
    "std::string delivery_request,delivery_reply;\nstd::string inv_pending,inv_result,inv_scan,native_inv_scan;")
edit(bridge,"inv_pending.clear();inv_scan.clear();native_inv_scan.clear();",
    "delivery_request.clear();delivery_reply.clear();inv_pending.clear();inv_scan.clear();native_inv_scan.clear();")
edit(bridge,"            if(!ground_scan.empty()&&self==host){",'''            {
                std::string work;
                {std::lock_guard<std::mutex> l(data);if(inv_generation==inventory_generation)work.swap(delivery_request);}
                if(!work.empty()){
                    std::string response;
                    if(!exchange(s.fd,work,response)){report("ERROR native delivery exchange");return;}
                    std::lock_guard<std::mutex> l(data);
                    if(inv_generation==inventory_generation&&!hide_pending&&response.size()<=512)
                        delivery_reply=std::move(response);
                }
            }
            if(!ground_scan.empty()&&self==host){''')
edit("src/bridge.h","CST_API int cst_give_submit(",
    "CST_API int cst_give_work(const char* request,char* output,unsigned capacity);\nCST_API int cst_give_submit(")
with bridge.open("a",encoding="utf-8") as f:
    f.write('''
int cst_give_work(const char* request,char* output,unsigned capacity){
    try{
        if(!request||!output||!capacity)return -1;
        const std::string q(request);
        if(q.size()>200||(q.rfind("NATIVEGIVEWORK ",0)!=0&&q.rfind("NATIVEGIVERECEIPT ",0)!=0)||
           q.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ")!=std::string::npos)return -1;
        std::lock_guard<std::mutex> l(data);
        if(stop||!current_self||!current_host||hide_pending)return -1;
        delivery_request=q;
        const int n=copy_world(delivery_reply,output,capacity);
        delivery_reply.clear();
        return n;
    }catch(...){return -1;}
}
''')
# The actor owns its native transfer progress across quickload and reconnect.
for folder in (Path("src"),root):
    copyfile("ci/cst_give_save.hpp",folder/"cst_give_save.hpp")
for filename in ("cst_give_item.hpp","cst_give_native.inc","cst_give_spawn.inc"):
    copyfile(Path("ci")/filename,root/filename)
edit(root/"Actor.h",'#include "actor_defs.h"','#include "actor_defs.h"\n#include "cst_give_save.hpp"')
edit(root/"Actor.h","    u64 cst_incarnation() const", "    cst_delivery::Cursor cst_give_cursor;\n    u64 cst_incarnation() const")
edit(root/"Actor_Network.cpp","bool CActor::net_Spawn(CSE_Abstract* DC)\n{",
    "bool CActor::net_Spawn(CSE_Abstract* DC)\n{\n    cst_give_cursor={};")
game_object=root/"GameObject.cpp"
edit(game_object,'#include "GameObject.h"','#include "GameObject.h"\n#include "Actor.h"')
edit(game_object,"    scriptBinder.save(net_packet);",'''    scriptBinder.save(net_packet);
    if(auto* actor=smart_cast<CActor*>(this)){
        if(actor->cst_give_cursor.scope){
            const auto footer=cst_delivery::encode_footer(actor->cst_give_cursor);
            R_ASSERT2(net_packet.w_tell()+footer.size()<NET_PacketSizeLimit,"CST actor receipt exceeds save packet");
            net_packet.w(footer.data(),static_cast<u32>(footer.size()));
        }
    }''')
edit(game_object,"void CGameObject::net_Load(IReader& ireader)\n{\n    load(ireader);",
    '''void CGameObject::net_Load(IReader& original)
{
    const auto size=original.elapsed();
    auto* actor=smart_cast<CActor*>(this);
    const auto prefix=actor?cst_delivery::load_footer(original.pointer(),size,actor->cst_give_cursor):size;
    IReader limited(original.pointer(),prefix);
    IReader& ireader=prefix==size?original:limited;
    if(prefix!=size)original.advance(size);
    load(ireader);''')
with (root/"Level_network_spawn.cpp").open("a",encoding="utf-8") as f:
    f.write('\n#include "cst_give_spawn.inc"\n')
edit(hook,'#include "cst_native_remote_object.inc"','''#include "cst_native_remote_object.inc"
#include "cst_give_item.hpp"
u16 cst_give_spawn(CLevel&,const cst_delivery::Item&,const char*,const Fvector&,u32,u16);''')
edit(ui_inventory,'#include "cst_give_ui.inc"','#include "cst_give_item.hpp"\n#include "cst_give_ui.inc"')
edit(hook,'#include "cst_native_stash_hook.inc"','#include "cst_native_stash_hook.inc"\n#include "cst_give_native.inc"')
edit(hook,'        auto start=reinterpret_cast<Start>(GetProcAddress(module,"cst_start"));',
    '''        give_exchange=reinterpret_cast<GiveExchange>(GetProcAddress(module,"cst_give_work"));
        auto start=reinterpret_cast<Start>(GetProcAddress(module,"cst_start"));''')
edit(hook,"        module=nullptr; tick=nullptr;", "        give_exchange=nullptr;give_receipt.clear();give_incarnation=0;next_give={};\n        module=nullptr; tick=nullptr;")
edit(hook,"                native_inventory_frame(*actor,map.c_str(),incarnation,now);",
    '''            {
                native_inventory_frame(*actor,map.c_str(),incarnation,now);
                give_frame(level,*actor,now);
            }''')
edit(bridge,"std::string delivery_request,delivery_reply;", "std::string delivery_request,delivery_reply;\nClock::time_point delivery_reply_at{};")
edit(bridge,"if(inv_generation==inventory_generation&&!hide_pending&&response.size()<=512)\n                        delivery_reply=std::move(response);",
    '''if(inv_generation==inventory_generation&&!hide_pending&&response.size()<=512){
                        delivery_reply=response=="OK NATIVEGIVERECEIPT"?"ACK "+work:std::move(response);
                        delivery_reply_at=Clock::now();
                    }''')
edit(bridge,"        const int n=copy_world(delivery_reply,output,capacity);",
    '''        if(Clock::now()-delivery_reply_at>std::chrono::seconds(3))delivery_reply.clear();
        const int n=copy_world(delivery_reply,output,capacity);''')
# Start a fresh save packet for actors that carry the optional receipt.
# Objects_net_Save returns the first unprocessed index to ClientSave.
edit(root/"Level_network.cpp","            Packet.w_u16(u16(P->ID()));",'''            auto* saving_actor=smart_cast<CActor*>(P);
            if(saving_actor&&saving_actor->cst_give_cursor.scope&&Packet.w_tell()>sizeof(u16))
                return start;
            Packet.w_u16(u16(P->ID()));''')
edit(root/"Level_network.cpp",'#include "Level.h"','#include "Level.h"\n#include "Actor.h"')
copyfile("ci/give_native_test.cpp","tests/give_native_test.cpp")
edit("CMakeLists.txt","add_executable(cst_actor_registry_test tests/actor_registry_test.cpp)",
    """add_executable(cst_give_native_test tests/give_native_test.cpp)
add_test(NAME give_native COMMAND cst_give_native_test)
add_executable(cst_actor_registry_test tests/actor_registry_test.cpp)""")
# Build 91: preserve native state-manager transition ownership.
edit(manager,"    bool cst_rest_play();",
    "    bool cst_rest_play(bool native_priority);")
edit(manager,"    bool cst_rest_continue(const std::string& next);",
    "    bool cst_rest_continue(const std::string& next);\n    bool cst_native_transition_pending() const;")
edit(manager_update,"    update_tracks();\n    play_delayed_callbacks();\n\n    if (cst_rest_play())\n        return;",
    "    const bool cst_has_rest=m_cst_rest_playing||!m_cst_rest_name.empty();\n    bool native_priority=cst_has_rest&&cst_native_transition_pending();\n    update_tracks();\n    native_priority=native_priority||(cst_has_rest&&cst_native_transition_pending());\n    play_delayed_callbacks();\n    native_priority=native_priority||(cst_has_rest&&cst_native_transition_pending());\n\n    if (cst_rest_play(native_priority))\n        return;")
edit(root/"CustomMonster.cpp","#include \"CustomMonster.h\"",
    "#include \"CustomMonster.h\"\n#include \"ai/stalker/ai_stalker.h\"\n#include \"stalker_animation_manager.h\"")
edit(root/"CustomMonster.cpp","    auto* owner=smart_cast<CInventoryOwner*>(this);\n    return !owner || (!owner->IsTalking() && !owner->IsTrading());",
    "    // A native finite/script-controller transition must finish locally.\n    // The existing route/idle lease guards will release the host claim;\n    // no planner lock, script queue or callback is forcibly cleared.\n    if(auto* stalker=smart_cast<CAI_Stalker*>(this))\n        if(stalker->animation().cst_native_transition_pending())return false;\n    auto* owner=smart_cast<CInventoryOwner*>(this);\n    return !owner || (!owner->IsTalking() && !owner->IsTrading());")
edit(hook,"            if((host.kind==\"npc\"&&!plan)||!cst_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){\n                ++native_skipped;continue;\n            }",
    "            if(host.kind==\"npc\"&&plan&&cst_npc_binding::state_eligible(here,host)){\n                if(auto* stalker=smart_cast<CAI_Stalker*>(npc)){\n                    if(stalker->animation().cst_native_transition_pending()){\n                        ++native_transition_deferred;\n                        // Existing cst_can_follow/cst_expire_follow checks\n                        // yield to native ownership on the next schedule.\n                        npc->cst_release_idle();\n                        stalker->animation().cst_rest_revoke();\n                        ++native_skipped;continue;\n                    }\n                }\n            }\n            if((host.kind==\"npc\"&&!plan)||!cst_npc_binding::state_eligible(here,host)||!npc->cst_can_follow()){\n                ++native_skipped;continue;\n            }")
edit(hook,"rest_waiting=0, rest_continued=0;",
    "rest_waiting=0, rest_continued=0, native_transition_deferred=0;")
edit(hook,"rest_continued=%u gap=%llu age_ms=%lld history_reset=%u\",",
    "rest_continued=%u gap=%llu age_ms=%lld history_reset=%u transition_deferred=%u\",")
edit(hook,"confirmed.gap_age_ms,unsigned(confirmed.gap_history_cleared));",
    "confirmed.gap_age_ms,unsigned(confirmed.gap_history_cleared),native_transition_deferred);")
# Build 92: direct supply delivery; preserve legacy offer protocol.
edit(server,"    if(op==\"NATIVEGIVESELECT2\"||op==\"NATIVEGIVECHECK\"||",
    "    if(op==\"NATIVEGIVESELECT3\"||op==\"NATIVEGIVESELECT2\"||op==\"NATIVEGIVECHECK\"||")
edit(server,"        if(op==\"NATIVEGIVESELECT\"||op==\"NATIVEGIVESELECT2\"){",
    "        if(op==\"NATIVEGIVESELECT\"||op==\"NATIVEGIVESELECT2\"||op==\"NATIVEGIVESELECT3\"){")
edit(server,"op==\"NATIVEGIVESELECT2\"?cst_give_client::read_native_selection",
    "(op==\"NATIVEGIVESELECT2\"||op==\"NATIVEGIVESELECT3\")?cst_give_client::read_native_selection")
edit(server,"            if(op==\"NATIVEGIVESELECT2\"){",
    "            if(op==\"NATIVEGIVESELECT2\"||op==\"NATIVEGIVESELECT3\"){")
edit(server,"            return world.native_give.request(world.actor_registry,request,nearby,now);",
    "            if(op==\"NATIVEGIVESELECT3\"){\n                const auto before=world.delivery.count();\n                const auto result=world.native_give.request_direct(world.actor_registry,request,nearby,now,\n                    world.delivery,[&](unsigned who){return world.campaign.player(who);},ready);\n                if(world.delivery.count()>before)\n                    std::cout<<\"[NATIVE GIVE] serial=\"<<world.delivery.count()<<\" stage=queued section=\"<<selection.payload.section<<std::endl;\n                return result;\n            }\n            return world.native_give.request(world.actor_registry,request,nearby,now);")
edit(bridge,"command.rfind(\"NATIVEGIVESELECT2 \",0)==0)command+=",
    "command.rfind(\"NATIVEGIVESELECT2 \",0)==0||command.rfind(\"NATIVEGIVESELECT3 \",0)==0)command+=")
# Build 92: never play CST rest while native locomotion is pending.
edit(manager,'    bool cst_rest_play(bool native_priority);',
    '    bool cst_rest_motion_ready() const;\n    bool cst_rest_play(bool native_priority);')
# Build 93: bidirectional selected dialogue notifications and cached quest evidence.
edit(server,"    if(op==\"DIALOGUE\"||op==\"DIALOGUEREAD\"||op==\"DIALOGUEGUEST\"){",
    "    if(op==\"DIALOGCHOICE\"){\n        static cst_dialogue::ChoiceFeed choices;\n        if(!id||!world.players.count(id)||line.size()>cst_dialogue::wire_limit)return \"ERR dialogue_arguments\";\n        cst_dialogue::Choice clicked;\n        if(!cst_dialogue::choice_parse(in,clicked))return \"ERR dialogue_arguments\";\n        const auto live=[&](unsigned who,const std::string& map){\n            const auto it=world.players.find(who);\n            return it!=world.players.end()&&it->second.level==map;\n        };\n        return cst_dialogue::choice_encode(choices.exchange(id,world.players.at(id).level,clicked,live));\n    }\n    if(op==\"DIALOGUE\"||op==\"DIALOGUEREAD\"||op==\"DIALOGUEGUEST\"){")
edit("src/bridge.h","CST_API int cst_dialogue_read(char* output,unsigned capacity);",
    "CST_API int cst_dialogue_read(char* output,unsigned capacity);\nCST_API int cst_dialogue_choice_submit(const char* fields);\nCST_API int cst_dialogue_choice_read(char* output,unsigned capacity);")
edit(root/"ui/UITalkWnd.cpp","    if(m_pCurrentDialog)\n        cst_talk_choice(m_pCurrentDialog->GetDialogID().c_str(),phrase_id.c_str());",
    "    if(m_pCurrentDialog){\n        cst_talk_choice(m_pCurrentDialog->GetDialogID().c_str(),phrase_id.c_str());\n        cst_talk_clicked(m_pCurrentDialog->GetPhraseText(phrase_id));\n    }")
edit(hook,"void cst_talk_display(const cst_dialogue::Sample& s);",
    "void cst_talk_display(const cst_dialogue::Sample& s);\ncst_dialogue::Choice cst_talk_clicked_sample();\nstd::string cst_talk_choice_text(const std::string& key);\nvoid cst_talk_choice_reset();")
edit(hook,"    Status dialogue_read=nullptr;",
    "    Status dialogue_read=nullptr;\n    SceneSubmit dialogue_choice_submit=nullptr;\n    Status dialogue_choice_read=nullptr;\n    cst_dialogue::ChoiceView peer_choice;")
edit(hook,"        if(world_role()==2)dialogue_submit(cst_dialogue::fields(::cst_talk_sample()).c_str());",
    "        peer_choice={};\n        if(dialogue_choice_submit&&dialogue_choice_read){\n            dialogue_choice_submit(cst_dialogue::choice_fields(::cst_talk_clicked_sample()).c_str());\n            char selected[cst_dialogue::wire_limit+1]{};\n            cst_dialogue::ChoiceView received;\n            if(dialogue_choice_read(selected,sizeof(selected))>0&&cst_dialogue::choice_decode(selected,received)&&\n               received.sender&&g_pGameLevel&&received.choice.map==Level().name().c_str())peer_choice=received;\n        }\n        if(world_role()==2)dialogue_submit(cst_dialogue::fields(::cst_talk_sample()).c_str());")
edit(hook,"        dialogue_read=reinterpret_cast<Status>(GetProcAddress(module,\"cst_dialogue_read\"));",
    "        dialogue_read=reinterpret_cast<Status>(GetProcAddress(module,\"cst_dialogue_read\"));\n        dialogue_choice_submit=reinterpret_cast<SceneSubmit>(GetProcAddress(module,\"cst_dialogue_choice_submit\"));\n        dialogue_choice_read=reinterpret_cast<Status>(GetProcAddress(module,\"cst_dialogue_choice_read\"));")
edit(hook,"::cst_talk_close();dialogue_submit=nullptr;dialogue_read=nullptr;",
    "::cst_talk_close();::cst_talk_choice_reset();peer_choice={};dialogue_choice_submit=nullptr;dialogue_choice_read=nullptr;dialogue_submit=nullptr;dialogue_read=nullptr;")
edit(hook,"    void native_draw(){\n        if(!acquire_hud_font())return;",
    "    void native_draw(){\n        if(!acquire_hud_font())return;\n        if(native_panel.hud!=cst_native_ui::Hud::Hidden&&env(\"CST_HUD\")==\"1\"&&\n           peer_choice.sender&&g_pGameLevel&&world_role&&world_role()&&\n           peer_choice.choice.map==Level().name().c_str()){\n            const auto text=::cst_talk_choice_text(peer_choice.choice.text);\n            const float edge=static_cast<float>(Device.dwWidth)-24.f;\n            const float max_width=static_cast<float>(Device.dwWidth)*.38f;\n            font->SetColor(0xffe6d9a8u);\n            const std::string heading=\"CST | Player #\"+std::to_string(peer_choice.sender);\n            font->Out((std::max)(16.f,edge-font->SizeOf_(heading.c_str())),108.f,\"%s\",heading.c_str());\n            std::istringstream words(text);std::string word,line;float y=132.f;unsigned lines=0;\n            while(words>>word){\n                auto next=line.empty()?word:line+\" \"+word;\n                if(!line.empty()&&font->SizeOf_(next.c_str())>max_width){\n                    font->Out((std::max)(16.f,edge-font->SizeOf_(line.c_str())),y,\"%s\",line.c_str());\n                    y+=20.f;line=word;if(++lines>=4){line.clear();break;}\n                }else line=std::move(next);\n            }\n            if(!line.empty())font->Out((std::max)(16.f,edge-font->SizeOf_(line.c_str())),y,\"%s\",line.c_str());\n        }")
edit(hook,"            quest_sample=0;\n            cst_quest_execution::gate.clear();\n            read_result=story_read(buf.data(),capacity);",
    "            quest_sample=0;\n            read_result=story_read(buf.data(),capacity);")
edit(hook,"            else cst_quest_execution::gate.clear();}",
    "            else cst_quest_execution::gate.retain_cached(v,map);}")
edit(hook,"        story_view=std::move(v);",
    "        if(world_role&&world_role()==1){\n            static cst_story::Clock::time_point cst_quest_log_at{};\n            if(now-cst_quest_log_at>=std::chrono::seconds(8)){\n                cst_quest_log_at=now;\n                Msg(\"[CST quest evidence] status=%s sample=%llu\",cst_quest_execution::gate.evidence(now),\n                    static_cast<unsigned long long>(quest_sample));\n                Msg(\"[CST quest compare] %s\",quest_notice.c_str());\n            }\n        }\n        story_view=std::move(v);")
# Build 95: recover recent NPC route identity, bounded native catch-up, and
# broaden only declarative task proof. Preserve all original native guards.
edit(stalker_move,"    m_current = m_target;\n    if(const auto* goal=cst_exact_goal()){",
    "    const bool cst_was_running=movement_type()==eMovementTypeRun;\n    m_current = m_target;\n    if(const auto* goal=cst_exact_goal()){")
edit(stalker_move,"        else if(m_current.m_movement_type==eMovementTypeStand)m_current.m_movement_type=eMovementTypeWalk;",
    "        else {\n            if(m_current.m_movement_type==eMovementTypeStand)m_current.m_movement_type=eMovementTypeWalk;\n            if(m_current.m_movement_type==eMovementTypeWalk&&m_current.m_body_state==eBodyStateStand&&\n               cst_ai_authority::route_catchup(at.x-goal->x,at.y-goal->y,at.z-goal->z,cst_was_running))\n                m_current.m_movement_type=eMovementTypeRun;\n        }")
edit(hook,"history_reset=%u transition_deferred=%u\",",
    "history_reset=%u transition_deferred=%u route_recovered=%u\",")
edit(hook,"unsigned(confirmed.gap_history_cleared),native_transition_deferred);",
    "unsigned(confirmed.gap_history_cleared),native_transition_deferred,confirmed.route_recovered);")
edit(quest_manager,"                   t->GetTaskType()==eTaskTypeStoryline&&\n                   !obj.m_completeInfos.empty()&&obj.m_failInfos.empty()&&",
    "                   cst_quest_execution::supported_type(static_cast<unsigned>(t->GetTaskType()))&&\n                   t->m_ReceiveTime==t->m_TimeToComplete&&\n                   !obj.m_completeInfos.empty()&&obj.m_failInfos.empty()&&",3)
edit(hook,"received.sender&&g_pGameLevel&&received.choice.map==Level().name().c_str())peer_choice=received;",
    "received.sender&&g_pGameLevel&&received.choice.map==Level().name().c_str()){\n                static unsigned last_choice_sender=0;\n                static uint64_t last_choice_serial=0;\n                if(last_choice_sender!=received.sender||last_choice_serial!=received.choice.serial){\n                    last_choice_sender=received.sender;last_choice_serial=received.choice.serial;\n                    Msg(\"[CST dialogue choice] sender=%u serial=%llu key=%s\",received.sender,\n                        static_cast<unsigned long long>(received.choice.serial),received.choice.text.c_str());\n                }\n                peer_choice=received;\n            }")
# Build 95 prevalidation: correct topic captions, prioritize fresh choice
# exchanges, and make side-task divergence visible without creating tasks.
edit(root/"ui/UITalkWnd.cpp","    shared_str phrase_id;",
    "    const bool cst_topic_selected=TopicMode();\n    shared_str phrase_id;")
edit(root/"ui/UITalkWnd.cpp","        cst_talk_clicked(m_pCurrentDialog->GetPhraseText(phrase_id));",
    "        cst_talk_clicked(cst_topic_selected?m_pCurrentDialog->DialogCaption():m_pCurrentDialog->GetPhraseText(phrase_id));")
edit(server,"        static cst_dialogue::ChoiceFeed choices;",
    "        static cst_dialogue::ChoiceFeed choices;\n        choices.scope(world.host);")
edit(hook,"        if(progress.available&&!progress.host_complete)quest_notice+=\" (partial)\";",
    "        if(progress.available&&!progress.host_complete)quest_notice+=\" (partial)\";\n        const auto side_progress=cst_quest::summarize(v,1);\n        if(side_progress.available)quest_notice+=\" | Side quests: \"+std::to_string(side_progress.shared_completed)+\"/\"+std::to_string(side_progress.completed)+\" shared completions\";")
edit(hook,"                Msg(\"[CST quest compare] %s\",quest_notice.c_str());",
    "                Msg(\"[CST quest compare] %s\",quest_notice.c_str());\n                const auto cst_host_tasks=v.members.find(v.host);\n                if(cst_host_tasks!=v.members.end()){\n                    const auto& remote=cst_host_tasks->second.journal;\n                    for(const auto& line:cst_quest::task_diagnostics(remote,j))\n                        Msg(\"[CST quest divergence] %s\",line.c_str());\n                }")
print("CST 0.77.0 Build 95 prevalidation review applied")


# Build 96 stabilization: the native target is intentionally retained when
# a confirmed host route overrides the current movement parameters. Once
# parked at the exact goal, that suspended target must not revoke rest.
# All original native script, callback, identity and freshness guards stay.
with (root/"CustomMonster.cpp").open("a",encoding="utf-8") as f:
    f.write("""
bool CCustomMonster::cst_rest_parked() const
{
    return cst_idle_parked&&cst_idle_epoch&&
        cst_ai_authority::valid(cst_idle_epoch,cst_idle_until,Device.dwTimeGlobal);
}
""")
for folder in (Path("src"),Path("engine"),root):
    edit(folder/"cst_npc_rest_animation.hpp",
        """inline bool rest_motion_ready(bool current_stand,bool target_stand,bool goal_reached,float speed){
    return current_stand&&target_stand&&goal_reached&&stationary(speed);
}""",
        """inline bool rest_motion_ready(bool current_stand,bool target_stand,bool goal_reached,float speed,
    bool parked_route=false){
    return current_stand&&(target_stand||parked_route)&&goal_reached&&stationary(speed);
}""")
edit(root/"cst_stalker_rest_animation.inc",
    """        reached,std::abs(movement.speed()));
}""",
    """        reached,std::abs(movement.speed()),goal&&reached&&object().cst_rest_parked());
}""")
# Add the exact generated policy to the existing native route fixture.
edit("tests/native_route_test.cpp",
    '#include "../upstream/src/xrGame/cst_ai_authority.hpp"',
    '#include "../upstream/src/xrGame/cst_ai_authority.hpp"\n#include "../upstream/src/xrGame/cst_npc_rest_animation.hpp"')
edit("tests/native_route_test.cpp","int main(){",
    """int main(){
    using cst_rest_animation::rest_motion_ready;
    CHECK(rest_motion_ready(true,true,true,0.f));
    CHECK(!rest_motion_ready(true,false,true,0.f));
    CHECK(rest_motion_ready(true,false,true,0.f,true));
    CHECK(!rest_motion_ready(false,false,true,0.f,true));
    CHECK(!rest_motion_ready(true,false,false,0.f,true));
    CHECK(!rest_motion_ready(true,false,true,.2f,true));
    CHECK(!rest_motion_ready(true,false,true,0.f,false));
    CHECK(!rest_motion_ready(true,false,true,-1.f,true));""")
print("CST Build 96 parked-route rest stabilization applied")


# 0.77.1 Advanced NPC Synchronization Fix — source-only milestone.
# Measure the entire eligible human population, rather than the first
# NPC whose error exceeds the threshold, with one bounded log per second.
edit(hook,"rest_waiting=0, rest_continued=0, native_transition_deferred=0;",
    """rest_waiting=0, rest_continued=0, native_transition_deferred=0;
        unsigned cst_position_count=0,cst_position_outside=0,cst_position_far=0;
        unsigned cst_position_host=0,cst_position_local=0,cst_position_mode=0;
        float cst_position_sum=0.f,cst_position_max=0.f;
        float cst_position_dx=0.f,cst_position_dy=0.f,cst_position_dz=0.f;""")
edit(hook,"unsigned(confirmed.gap_history_cleared),native_transition_deferred,confirmed.route_recovered);",
    """unsigned(confirmed.gap_history_cleared),native_transition_deferred,confirmed.route_recovered);
        static u32 cst_last_position_log=0;
        if(cst_position_count&&(!cst_last_position_log||Device.dwTimeGlobal-cst_last_position_log>=1000)){
            cst_last_position_log=Device.dwTimeGlobal;
            Msg("[CST NPC position summary] count=%u outside=%u far=%u mean=%.3f max=%.3f",
                cst_position_count,cst_position_outside,cst_position_far,
                cst_position_sum/float(cst_position_count),cst_position_max);
            if(cst_position_max>=.25f)
                Msg("[CST NPC position] host=%u local=%u error=%.3f mode=%u dx=%.3f dy=%.3f dz=%.3f",
                    cst_position_host,cst_position_local,cst_position_max,cst_position_mode,
                    cst_position_dx,cst_position_dy,cst_position_dz);
        }""")
# Regressions use the real generated native movement include. The old
# expectation of immediate invalidation now applies only to large changes,
# new graph cells, invalid ownership or expired leases.
edit("tests/native_route_test.cpp",
    "    CHECK(async.m_cst_pending_vertex==u32(-1));\n    CHECK(!async.cst_follow(2,&target)&&!async.cst_exact_goal());",
    """    CHECK(async.m_cst_pending_vertex==u32(-1));
    const auto old_deadline=async.m_cst_until;
    CHECK(!async.cst_follow(2,&target)&&async.cst_exact_goal());
    CHECK(async.cst_exact_goal()->x==moved.x);
    CHECK(async.m_cst_until==old_deadline);
    CHECK(async.m_cst_pending_vertex==2&&async.m_cst_pending_goal.x==target.x);""")
edit("tests/native_route_test.cpp",
    "    CMovementManager missing;",
    """    CMovementManager grace;
    CHECK(grace.cst_follow(2,&moved));
    grace.distributed=true;
    cst_ai_authority::revoke();
    const auto grace_until=grace.m_cst_until;
    CHECK(!grace.cst_follow(2,&target)&&grace.cst_exact_goal());
    CHECK(grace.m_cst_until==grace_until);
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==target.x);
    grace.distributed=true;
    cst_ai_authority::revoke();
    const Fvector far_goal{2.1f,0,0};
    CHECK(!grace.cst_follow(2,&far_goal)&&!grace.cst_exact_goal());
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==far_goal.x);
    grace.distributed=true;
    cst_ai_authority::revoke();
    const Fvector other_cell{1.8f,0,0};
    CHECK(!grace.cst_follow(1,&other_cell)&&!grace.cst_exact_goal());
    grace.distributed=false;
    grace.cst_expire_follow();
    CHECK(grace.cst_exact_goal()&&grace.cst_exact_goal()->x==other_cell.x);
    grace.cst_cancel_follow();
    CHECK(!grace.cst_exact_goal());
    CMovementManager missing;""")
print("CST 0.77.1 Advanced NPC Synchronization Fix source milestone applied")


# 0.77.2 Advanced Animation Synchronization — source-only milestone.
# Retain a parked visual pose through small speed fluctuations only while
# the checked route remains stationary. Never override native motion.
for folder in (Path("src"),Path("engine"),root):
    edit(folder/"cst_npc_rest_animation.hpp",
    "inline bool rest_motion_ready(bool current_stand,bool target_stand,bool goal_reached,float speed,\n    bool parked_route=false){\n    return current_stand&&(target_stand||parked_route)&&goal_reached&&stationary(speed);\n}",
    "inline bool rest_motion_ready(bool current_stand,bool target_stand,bool goal_reached,float speed,\n    bool parked_route=false,bool continuing=false){\n    const bool speed_ready=stationary(speed)||(parked_route&&continuing&&\n        std::isfinite(speed)&&speed>=0.f&&speed<.15f);\n    return current_stand&&(target_stand||parked_route)&&goal_reached&&speed_ready;\n}\n// A transient locomotion interruption can retain finite occurrence history,\n// but only within the still-valid grant and without any native owner.\ninline bool retain_interrupted_grant(bool lease_current,bool model_ready,bool native_safe,\n    bool native_owner,bool motion_ready){\n    return lease_current&&model_ready&&native_safe&&!native_owner&&!motion_ready;\n}")
for folder in (Path("src"),Path("engine"),root):
    edit(folder/"cst_npc_rest_animation.hpp",
    "    return first?delta:(std::max)(-.08f,(std::min)(.08f,delta));",
    "    // Do not chase tiny network/quantization jitter on a running loop.\n    // First alignment and forward-only finite transitions are unchanged.\n    if(!first&&!once&&std::abs(delta)<.025f)return 0.f;\n    return first?delta:(std::max)(-.08f,(std::min)(.08f,delta));")
edit(root/"cst_stalker_rest_animation.inc",
    "        reached,std::abs(movement.speed()),goal&&reached&&object().cst_rest_parked());",
    "        reached,std::abs(movement.speed()),goal&&reached&&object().cst_rest_parked(),\n        m_cst_rest_playing);")
edit(manager,
    "    bool m_cst_rest_phase_pending=false;",
    "    bool m_cst_rest_phase_pending=false;\n    bool m_cst_rest_wait_fresh=false;")
edit(root/"cst_stalker_rest_animation.inc",
    "    m_cst_rest_phase_pending=true;\n    m_cst_rest_epoch=cst_ai_authority::current();",
    "    m_cst_rest_phase_pending=true;\n    m_cst_rest_wait_fresh=false;\n    m_cst_rest_epoch=cst_ai_authority::current();")
edit(root/"cst_stalker_rest_animation.inc",
    "    m_cst_rest_phase=cst_rest_animation::unknown_phase;m_cst_rest_phase_pending=false;",
    "    m_cst_rest_phase=cst_rest_animation::unknown_phase;m_cst_rest_phase_pending=false;\n    m_cst_rest_wait_fresh=false;")
edit(root/"cst_stalker_rest_animation.inc",
    "    const bool ready=!native_priority&&!native_owner&&m_skeleton_animated&&!m_cst_rest_name.empty()&&",
    "    const bool lease_current=cst_ai_authority::valid(m_cst_rest_epoch,m_cst_rest_until,Device.dwTimeGlobal);\n    const bool native_safe=object().cst_can_follow()&&!object().animation_movement_controlled();\n    // Never automatically replay a released visual grant. A fresh accepted\n    // host observation must clear the wait, or the original lease expires.\n    if(m_cst_rest_wait_fresh){\n        if(!lease_current||!m_skeleton_animated||!native_safe||native_owner||native_priority)\n            cst_rest_reset();\n        return false;\n    }\n    const bool ready=!native_priority&&!native_owner&&m_skeleton_animated&&!m_cst_rest_name.empty()&&")
edit(root/"cst_stalker_rest_animation.inc",
    "    }\n    cst_rest_reset();\n    return false;\n}",
    "    }\n    if(m_cst_rest_playing&&cst_rest_animation::retain_interrupted_grant(\n        lease_current,m_skeleton_animated!=nullptr,native_safe,native_owner||native_priority,\n        cst_rest_motion_ready())){\n        // Keep the occurrence tracker, not the animation or its authority.\n        // No deadline extension and no native callback or track ownership.\n        m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);\n        m_cst_rest_playing=false;m_cst_rest_phase_pending=false;\n        m_cst_rest_wait_fresh=true;\n        return false;\n    }\n    cst_rest_reset();\n    return false;\n}")
edit("tests/native_route_test.cpp",
    "    CHECK(!rest_motion_ready(true,false,true,-1.f,true));",
    "    CHECK(!rest_motion_ready(true,false,true,-1.f,true));\n    CHECK(rest_motion_ready(true,false,true,.12f,true,true));\n    CHECK(!rest_motion_ready(true,false,true,.12f,true,false));\n    CHECK(!rest_motion_ready(true,true,true,.12f,false,true));\n    CHECK(!rest_motion_ready(false,false,true,.12f,true,true));\n    CHECK(!rest_motion_ready(true,false,false,.12f,true,true));\n    CHECK(!rest_motion_ready(true,false,true,.15f,true,true));\n    using cst_rest_animation::retain_interrupted_grant;\n    CHECK(retain_interrupted_grant(true,true,true,false,false));\n    CHECK(!retain_interrupted_grant(false,true,true,false,false));\n    CHECK(!retain_interrupted_grant(true,false,true,false,false));\n    CHECK(!retain_interrupted_grant(true,true,false,false,false));\n    CHECK(!retain_interrupted_grant(true,true,true,true,false));\n    CHECK(!retain_interrupted_grant(true,true,true,false,true));\n    using cst_rest_animation::correction;\n    CHECK(correction(.5f,510,false,false)==0.f);\n    CHECK(correction(.99f,5,false,false)==0.f);\n    CHECK(correction(.5f,510,false,true)>0.f);\n    CHECK(correction(.8f,200,true,false)==0.f);\n    CHECK(correction(.2f,210,true,false)>0.f);\n    CHECK(correction(.95f,50,false,false)>.079f);")
print("CST 0.77.2 Advanced Animation Synchronization source milestone applied")


# 0.77.3 Advanced A-Life Stabilization — source-only milestone.
# Reject invalid native squad IDs and stale member pointers before access.
edit(zone,
    "            if(!group->squad_members().empty()){\n                auto* first=group->squad_members().begin()->second;\n                if(first)r.team=first->s_team;\n            }",
    "            if(!group->squad_members().empty()){\n                const auto& entry=*group->squad_members().begin();\n                auto* first=entry.second;\n                if(entry.first!=ALife::_OBJECT_ID(-1)&&first&&\n                   registry.object(entry.first,true)==first&&first->ID==entry.first&&first->m_group_id==group->ID)\n                    r.team=first->s_team;\n                else complete=areas_complete=false;\n            }")
edit(zone,
    "                if(!m||registry.object(member.first,true)!=m||m->ID!=member.first||m->m_group_id!=group->ID)\n                    complete=false;",
    "                if(member.first==ALife::_OBJECT_ID(-1)||!m||\n                   registry.object(member.first,true)!=m||m->ID!=member.first||m->m_group_id!=group->ID)\n                    complete=areas_complete=false;")
# The registry alias was installed by the preceding authority overlay.
site_anchor="            if(creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1))\n                r.site=cst_zone_name(registry.object(creature->m_smart_terrain_id,true));"
site_legacy=site_anchor.replace("registry.object(", "manager.objects().object(")
site_source=zone.read_text(encoding="utf-8")
if site_source.count(site_anchor)+site_source.count(site_legacy)!=1:
    raise RuntimeError("Unexpected native smart terrain census anchor")
edit(zone, site_anchor if site_anchor in site_source else site_legacy,
    "            if(creature->m_smart_terrain_id!=ALife::_OBJECT_ID(-1)){\n                auto* site=registry.object(creature->m_smart_terrain_id,true);\n                r.site=cst_zone_name(site);\n                if(!site||!smart_cast<CSE_ALifeSmartZone*>(site))\n                    complete=false;\n            }")
edit(authority_mail,
    "    uint64_t generation=0;",
    "    uint64_t generation=0,request_epoch=0;")
edit(authority_mail,
    "        role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;authority_deadline=deadline;",
    "        if(role!=r||map!=m||reconcile!=enabled||entities!=entity_enabled||\n           remote.owner!=snap.owner){\n            ++request_epoch;latest.clear();authority_report.clear();corrected=0;\n        }\n        role=r;map=m;reconcile=enabled;entities=entity_enabled;remote=snap;authority_deadline=deadline;")
edit(authority_mail,
    "++generation;role=0;",
    "++generation;++request_epoch;role=0;")
edit(authority_mail,
    "bool entities=false;Clock::time_point authority_deadline{};};",
    "bool entities=false;Clock::time_point authority_deadline{};uint64_t epoch=0;};")
edit(authority_mail,
    "return {role,reconcile,generation,map,remote,entities,authority_deadline};",
    "return {role,reconcile,generation,map,remote,entities,authority_deadline,request_epoch};")
edit(authority_mail,
    "return generation==r.gen&&role==r.role&&map==r.map&&",
    "return generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&")
edit(authority_mail,
    "if(generation==r.gen&&role==r.role&&map==r.map&&entities==r.entities){",
    "if(generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&entities==r.entities){")
edit("tests/authority_mailbox_test.cpp",
    "    box.reset();\n    if(box.still_current(r)||box.request().role)return 6;",
    "    box.reset();\n    if(box.still_current(r)||box.request().role)return 6;\n    box.configure(1,\"marsh\",true,snap,true,future);\n    const auto a=box.request();\n    if(!a.role||!box.still_current(a))return 7;\n    // A disable/enable cycle must invalidate the old request even if\n    // all visible fields and the census revision return to their old values.\n    box.configure(1,\"marsh\",false,snap,false,future);\n    box.configure(1,\"marsh\",true,snap,true,future);\n    if(box.still_current(a))return 8;\n    box.publish(a,\"obsolete\",1);\n    if(!box.get().first.empty())return 9;\n    box.reset();\n    box.configure(1,\"marsh\",true,snap,true,future);\n    const auto b=box.request();\n    auto other=snap;other.owner=2;\n    box.configure(1,\"marsh\",true,other,true,future);\n    box.configure(1,\"marsh\",true,snap,true,future);\n    if(box.still_current(b))return 10;\n    box.publish(b,\"obsolete_owner\",1);\n    if(!box.get().first.empty())return 11;")
for folder in (Path("engine"),root):
    edit(folder/"cst_population.hpp",
    "        if(owner_!=host.owner||scope_!=c.scope||g0_!=c.guid0||g1_!=c.guid1||vertices_!=c.vertices||\n           now<at_||now-at_>std::chrono::seconds(3))clear();\n        if(owner_&&host.revision<revision_)return out;",
    "        if(owner_!=host.owner||scope_!=c.scope||g0_!=c.guid0||g1_!=c.guid1||vertices_!=c.vertices||\n           now<at_)clear();\n        if(owner_&&host.revision<revision_)return out;\n        if(owner_&&now-at_>std::chrono::seconds(3)){\n            missing_.clear();extra_.clear();displaced_.clear();\n            if(host.revision==revision_)return out;\n        }")
edit("tests/population_test.cpp",
    "    std::cout<<\"PASS population comparison, partial faction diagnostics and exact roster coverage\\n\";",
    "    // Expired duplicate snapshots cannot seed three independent samples.\n    cst_population::History delayed;\n    snap.owner=3;snap.revision=20;\n    assert(!delayed.update(replaced,snap,now).stable_missing);\n    auto later=now+std::chrono::seconds(4);\n    assert(!delayed.update(replaced,snap,later).stable_missing);\n    auto stale=snap;stale.revision=19;\n    assert(!delayed.update(replaced,stale,later).stable_missing);\n    ++snap.revision;assert(!delayed.update(replaced,snap,later).stable_missing);\n    ++snap.revision;assert(!delayed.update(replaced,snap,later).stable_missing);\n    ++snap.revision;assert(delayed.update(replaced,snap,later).stable_missing==1);\n    std::cout<<\"PASS population comparison, partial faction diagnostics and exact roster coverage\\n\";")
print("CST 0.77.3 Advanced A-Life Stabilization source milestone applied")


# 0.77.4 Advanced Quest Synchronization — source-only milestone.
# Distinguish a new host upload from polling a cached server journal.
# Keep STORYREAD unchanged for legacy diagnostics; STORYREAD2 adds host evidence.
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "struct Member {Journal journal;bool ready=false;Clock::time_point at{};};",
    "struct Member {Journal journal;bool ready=false;Clock::time_point at{};uint64_t observation=0;};")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "    uint64_t revision=0;unsigned host=0,total=0;",
    "    uint64_t revision=0;unsigned host=0,total=0;\n    uint64_t host_observation=0;\n    unsigned host_age_ms=0;")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "    if(!end(in))return false;\n    output=std::move(s);return true;",
    "    if(!end(in)){\n        if(!(in>>op>>s.host_observation>>s.host_age_ms)||op!=\"H\"||\n           !s.host_observation||s.host_age_ms>4000||!s.members.count(s.host)||!end(in))return false;\n    }\n    output=std::move(s);return true;")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "    uint64_t revision=1,next_event=1;",
    "    uint64_t revision=1,next_event=1,next_observation=1;")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "if(i!=members.end()&&i->second.journal==j){i->second.at=Clock::now();return \"OK STORYSCAN\";}",
    "if(i!=members.end()&&i->second.journal==j){i->second.at=Clock::now();i->second.observation=next_observation++;return \"OK STORYSCAN\";}")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "members[id]=Member{std::move(j),false,Clock::now()};",
    "members[id]=Member{std::move(j),false,Clock::now(),next_observation++};")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "std::string view(unsigned host,unsigned total){",
    "std::string view(unsigned host,unsigned total,bool host_evidence=false){")
for folder in (Path("src"),root):
    edit(folder/"cst_story.hpp",
    "        s<<' '<<events.size();for(const auto& e:events)s<<\" E \"<<e.seq<<' '<<e.task<<' '<<e.kind<<' '<<e.before<<' '<<e.after;\n        return s.str();",
    "        s<<' '<<events.size();for(const auto& e:events)s<<\" E \"<<e.seq<<' '<<e.task<<' '<<e.kind<<' '<<e.before<<' '<<e.after;\n        const auto h=members.find(host);\n        if(host_evidence&&h!=members.end()&&h->second.observation){\n            const auto age=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-h->second.at).count();\n            if(age>=0&&age<=4000)s<<\" H \"<<h->second.observation<<' '<<age;\n        }\n        return s.str();")
edit("src/server.cpp",
    "    if(op==\"STORYREAD\" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());",
    "    if(op==\"STORYREAD2\" && end(in)) return world.story.view(world.host,(unsigned)world.players.size(),true);\n    if(op==\"STORYREAD\" && end(in)) return world.story.view(world.host,(unsigned)world.players.size());")
edit(bridge,
    "                    if(!exchange(s.fd,\"STORYREAD\",reply)){report(\"ERROR story read\");return;}",
    "                    if(!exchange(s.fd,\"STORYREAD2\",reply)){report(\"ERROR story read\");return;}\n                    if(reply.rfind(\"ERR\",0)==0&&!exchange(s.fd,\"STORYREAD\",reply)){report(\"ERROR story legacy read\");return;}")
for folder in (Path("src"),root):
    edit(folder/"cst_quest_execution.hpp",
    "    // The fallback cache is allowed only to retain identical evidence;",
    "    // Runtime proof is keyed by a host upload, not by the guest receive serial.\n    // The server supplies a bounded age; repeated views never renew evidence.\n    void publish_host(const cst_story::Snapshot& snapshot,const std::string& map,\n                      cst_story::Clock::time_point now=cst_story::Clock::now()){\n        if(!enabled_)return;\n        const auto h=snapshot.members.find(snapshot.host);\n        if(!snapshot.host_observation||snapshot.host_age_ms>1500||\n           h==snapshot.members.end()||h->second.journal.map!=map||\n           !h->second.journal.complete||!cst_story::valid(h->second.journal)){\n            clear();return;\n        }\n        if(host_==snapshot.host&&journal_.map==map&&sample_){\n            if(snapshot.host_observation<sample_||snapshot.revision<revision_)return;\n            if(snapshot.host_observation==sample_){\n                if(!(h->second.journal==journal_)){clear();return;}\n                revision_=snapshot.revision;\n                return;\n            }\n        }\n        const auto observed=now-std::chrono::milliseconds(snapshot.host_age_ms);\n        publish(snapshot,map,observed,snapshot.host_observation);\n    }\n    // The fallback cache is allowed only to retain identical evidence;")
edit(hook,
    "if(quest_sample)cst_quest_execution::gate.publish(v,map,now,quest_sample);",
    "if(quest_sample)cst_quest_execution::gate.publish_host(v,map,now);")
edit("tests/shared_quest_execution_test.cpp",
    "    std::cout<<\"PASS shared quest root proof, side quest proof, bounded delay and journal reconciliation\\n\";",
    "    // Two guest polls of one host upload never authorize completion.\n    Gate uploads(true);\n    Snapshot observed;observed.host=1;observed.revision=50;observed.total=2;\n    observed.members[1].journal=j;\n    observed.host_observation=10;\n    auto ready=[&](Clock::time_point when){return uploads.completed(\"marsh\",\"task\",0,3,1,{\"quest_done\"},when);};\n    uploads.publish_host(observed,\"marsh\",now);\n    if(ready(now))return 21;\n    ++observed.revision;\n    uploads.publish_host(observed,\"marsh\",now+std::chrono::milliseconds(100));\n    if(ready(now+std::chrono::milliseconds(100)))return 22;\n    ++observed.host_observation;\n    uploads.publish_host(observed,\"marsh\",now+std::chrono::milliseconds(200));\n    if(!ready(now+std::chrono::milliseconds(200)))return 23;\n    uploads.publish_host(observed,\"marsh\",now+std::chrono::milliseconds(1700));\n    if(ready(now+std::chrono::milliseconds(2100)))return 24;\n    observed.host_age_ms=1600;\n    uploads.publish_host(observed,\"marsh\",now+std::chrono::milliseconds(2100));\n    if(ready(now+std::chrono::milliseconds(2100)))return 25;\n    observed.host_age_ms=0;observed.host_observation=0;\n    uploads.publish_host(observed,\"marsh\",now);\n    if(ready(now))return 26;\n    // A real host submission changes evidence; a guest submission does not.\n    Store store;\n    auto submit=[&](unsigned who){std::ostringstream wire;write(wire,j);\n        std::istringstream input(wire.str());return store.submit(who,1,\"marsh\",input)==\"OK STORYSCAN\";};\n    Snapshot first,polled,guest_update,second,legacy;\n    if(!submit(1)||!parse(store.view(1,2,true),first)||!first.host_observation)return 27;\n    if(!parse(store.view(1,2,true),polled)||polled.host_observation!=first.host_observation)return 28;\n    if(!submit(2)||!parse(store.view(1,2,true),guest_update)||\n       guest_update.host_observation!=first.host_observation)return 29;\n    if(!submit(1)||!parse(store.view(1,2,true),second)||\n       second.host_observation<=first.host_observation)return 30;\n    if(!parse(store.view(1,2),legacy)||legacy.host_observation)return 31;\n    std::cout<<\"PASS shared quest root proof, side quest proof, bounded delay and journal reconciliation\\n\";")
print("CST 0.77.4 Advanced Quest Synchronization source milestone applied")

# 0.77.5 Advanced Dialogue Synchronization — source-only milestone.
# Per-player sequence watermarks persist across map changes, but not a
# disconnected player. The choice notification is not a debug overlay.
edit(server, "        choices.scope(world.host);",
    "        choices.scope(world.host);\n        choices.prune([&](unsigned who){return world.players.count(who)!=0;});")
edit(hook, 'if(native_panel.hud!=cst_native_ui::Hud::Hidden&&env("CST_HUD")=="1"&&\n           peer_choice.sender',
    'if(native_panel.hud!=cst_native_ui::Hud::Hidden&&\n           peer_choice.sender')
print("CST 0.77.5 Advanced Dialogue Synchronization source milestone applied")


# 0.77.6 Advanced World Object Synchronization — source-only milestone.
# The dynamic world header and 280 hook carry the revised evidence gate.
# Keep the legacy interaction overlay diagnostic-only when dynamic_read
# is present, so the two paths never both change the same object.
print("CST 0.77.6 Advanced World Object Synchronization source milestone applied")


# 0.77.7 Advanced Inventory Stabilization — source-only milestone.
# Scope worker replies to the exact command and preserve asynchronous delivery.
edit(bridge,
    "std::string delivery_request,delivery_reply;\nClock::time_point delivery_reply_at{};",
    "std::string delivery_request,delivery_reply,delivery_answered;\nClock::time_point delivery_reply_at{};")
edit(bridge,
    "delivery_request.clear();delivery_reply.clear();inv_pending.clear();",
    "delivery_request.clear();delivery_reply.clear();delivery_answered.clear();delivery_reply_at={};inv_pending.clear();")
edit(bridge,
    "                        delivery_reply_at=Clock::now();",
    "                        delivery_answered=work;\n                        delivery_reply_at=Clock::now();")
edit(bridge,
    "        delivery_request=q;\n        if(Clock::now()-delivery_reply_at>std::chrono::seconds(3))delivery_reply.clear();\n        const int n=copy_world(delivery_reply,output,capacity);\n        delivery_reply.clear();\n        return n;",
    "        delivery_request=q;\n        const auto now=Clock::now();\n        if(!cst_delivery::reply_matches(q,delivery_answered,\n            now>=delivery_reply_at&&now-delivery_reply_at<=std::chrono::seconds(3))){\n            delivery_reply.clear();delivery_answered.clear();output[0]=0;return 0;\n        }\n        const int n=copy_world(delivery_reply,output,capacity);\n        delivery_reply.clear();delivery_answered.clear();\n        return n;")
print("CST 0.77.7 Advanced Inventory Stabilization source milestone applied")

# 0.77.8 Advanced Performance Optimization — source-only milestone.
# Preserve the existing dynamic age validation and expiry while retaining
# the per-worker output capacity instead of allocating it for every read.
edit(bridge, "cst_engine_opt::DynamicAge dynamic_age;",
    "cst_engine_opt::DynamicAge dynamic_age;\nstd::string dynamic_read_scratch;")
edit(bridge, "        std::string fresh;\n        if(!dynamic_age.fresh(dynamic_snapshot,elapsed,fresh)){output[0]=0;return 0;}\n        return copy_world(fresh,output,capacity);",
    "        if(!dynamic_age.fresh(dynamic_snapshot,elapsed,dynamic_read_scratch)){output[0]=0;return 0;}\n        return copy_world(dynamic_read_scratch,output,capacity);")
edit(bridge, "dynamic_pending.clear();dynamic_snapshot.clear();dynamic_age={};dynamic_enabled=false;",
    "dynamic_pending.clear();dynamic_snapshot.clear();dynamic_age={};std::string().swap(dynamic_read_scratch);dynamic_enabled=false;")
print("CST 0.77.8 Advanced Performance Optimization source milestone applied")


# 0.77.9 Complete Source Review — source-only integration fixes.
edit(root/"cst_entity_engine.inc",
    "    static uint64_t generation=0,authority=0;",
    "    static uint64_t generation=0,authority=0,request_epoch=0;")
edit(root/"cst_entity_engine.inc",
    "        tracker.clear();owned.clear();generation=request.gen;authority=request.remote.owner;\n    }\n    if(!request.entities||!request.reconcile||request.role!=1){\n        tracker.clear();owned.clear();return 0;\n    }",
    "        tracker.clear();owned.clear();generation=request.gen;authority=request.remote.owner;\n    }\n    // A temporary authorization interruption does not forget which\n    // native replicas were already created in this registry.\n    if(request_epoch!=request.epoch){tracker.invalidate();request_epoch=request.epoch;}\n    if(!request.entities||!request.reconcile||request.role!=1){\n        tracker.invalidate();return 0;\n    }")
edit(authority_mail,
    "if(generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&entities==r.entities){",
    "if(generation==r.gen&&request_epoch==r.epoch&&role==r.role&&map==r.map&&\n           reconcile==r.reconcile&&entities==r.entities&&\n           (!r.reconcile||(remote.owner==r.remote.owner&&remote.revision==r.remote.revision&&\n             Clock::now()<=authority_deadline&&Clock::now()<=r.authority_deadline))){")
edit("tests/authority_mailbox_test.cpp",
    "    if(box.still_current(r))return 5;",
    "    if(box.still_current(r))return 5;\n    box.publish(r,\"stale_revision\",1);\n    if(!box.get().first.empty())return 12;")
edit(bridge,
    "        const int result=copy_world(story_snapshot,output,capacity);\n        if(result>0)*sample=story_sample_serial;",
    "        std::string fresh=story_snapshot;\n        const auto evidence=fresh.rfind(\" H \");\n        if(evidence!=std::string::npos){\n            std::istringstream trailer(fresh.substr(evidence+3));\n            uint64_t observation=0;unsigned age=0;\n            const auto elapsed=std::chrono::duration_cast<milliseconds>(Clock::now()-story_received).count();\n            if(!(trailer>>observation>>age)||!observation||age>4000||elapsed<0||\n               !cst_story::end(trailer))return 0;\n            const auto effective=(std::min)(int64_t(4000),int64_t(age)+elapsed);\n            fresh.resize(evidence);\n            fresh+=\" H \"+std::to_string(observation)+\" \"+std::to_string(effective);\n        }\n        const int result=copy_world(fresh,output,capacity);\n        if(result>0)*sample=story_sample_serial;")
print("CST 0.77.9 Complete Source Review source milestone applied")


# 0.78.0 Stabilization Release source candidate (no compilation or packaging).
edit(menu,
    "#include \"cst_coop_menu_native.inc\"",
    "#include \"cst_coop_menu_native.inc\"\n#ifdef _WIN32\nstatic UINT cst_menu_language(const xr_vector<CUIStatic*>& buttons);\nstatic std::string cst_menu_encode(const wchar_t* value,UINT cp);\n#endif")
edit(menu,
    "        st->SetText(\"Cooperative\");st->SetTextColor(color);",
    "        const auto cst_main_cp=cst_menu_language(lst);\n        const auto cst_main_label=cst_menu_encode(L\"\\u041a\\u043e\\u043e\\u043f\\u0435\\u0440\\u0430\\u0442\\u0438\\u0432\",cst_main_cp);\n        st->SetText(cst_main_label.empty()?\"Cooperative\":cst_main_label.c_str());\n        st->SetTextColor(color);")
copyfile("ci/STABILIZATION_RELEASE_0780.md","ci-runtime/STABILIZATION_RELEASE_0780.md")
for doc in (Path("ci-runtime/CST_0.78.0_README.txt"),Path("ci-runtime/CST_README.txt")):
    with doc.open("a",encoding="utf-8") as f:
        f.write("\n0.78.0: Stabilization Release candidate, source updates 0.77.1–0.77.9. Русский пункт «Кооператив» в главном меню; английский для английской локализации. См. STABILIZATION_RELEASE_0780.md. Компиляция и игровая проверка обязательны перед публикацией.\n")
print("CST 0.78.0 Stabilization Release source candidate applied")


# 0.78.1 Crash & Save Reload Fix: source milestone only.
# Block native replication during world removal and reject late pose responses.
copyfile("ci/cst_reload_guard.hpp","src/cst_reload_guard.hpp")
copyfile("ci/save_reload_guard_test.cpp","tests/save_reload_guard_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_save_reload_guard_test tests/save_reload_guard_test.cpp)\nadd_test(NAME save_reload_guard COMMAND cst_save_reload_guard_test)\n")
copyfile("ci/CRASH_SAVE_RELOAD_0781.md","ci-runtime/CRASH_SAVE_RELOAD_0781.md")
print("CST 0.78.1 Crash & Save Reload Fix source milestone applied")

# 0.78.2 Engine Performance Optimization — source milestone only.
for folder in (Path("src"),root):
    copyfile("ci/cst_remote_frame_budget.hpp",folder/"cst_remote_frame_budget.hpp")
copyfile("ci/remote_frame_budget_test.cpp","tests/remote_frame_budget_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_remote_frame_budget_test tests/remote_frame_budget_test.cpp)\nadd_test(NAME remote_frame_budget COMMAND cst_remote_frame_budget_test)\n")
copyfile("ci/ENGINE_PERFORMANCE_0782.md","ci-runtime/ENGINE_PERFORMANCE_0782.md")
print("CST 0.78.2 Engine Performance Optimization source milestone applied")

# 0.78.3 Network Interpolation — source milestone only.
copyfile("ci/network_interpolation_test.cpp","tests/network_interpolation_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_network_interpolation_test tests/network_interpolation_test.cpp)\nadd_test(NAME network_interpolation COMMAND cst_network_interpolation_test)\n")
copyfile("ci/NETWORK_INTERPOLATION_0783.md","ci-runtime/NETWORK_INTERPOLATION_0783.md")
print("CST 0.78.3 Network Interpolation source milestone applied")

# 0.78.4 Player Animation Synchronization — source milestone only.
for folder in (Path("src"),root):
    copyfile("ci/cst_player_animation.hpp",folder/"cst_player_animation.hpp")
copyfile("ci/player_animation_test.cpp","tests/player_animation_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_player_animation_test tests/player_animation_test.cpp)\nadd_test(NAME player_animation COMMAND cst_player_animation_test)\n")
copyfile("ci/PLAYER_ANIMATION_0784.md","ci-runtime/PLAYER_ANIMATION_0784.md")
print("CST 0.78.4 Player Animation Synchronization source milestone applied")

# 0.78.5 Player Lifecycle & Respawn — source milestone only.
copyfile("ci/cst_player_lifecycle.hpp","src/cst_player_lifecycle.hpp")
remote=Path("src/remote_players.hpp")
edit(remote,'#include "cst_player_equipment.hpp"', '#include "cst_player_equipment.hpp"\n#include "cst_player_lifecycle.hpp"')
edit(remote,'    std::map<unsigned,Track> tracks;', '    std::map<unsigned,Track> tracks;\n    cst_player_life::History life_history;')
edit(remote,'void clear(){tracks.clear();received=-1;}', 'void clear(){tracks.clear();life_history.clear();received=-1;}')
edit(remote,'        if(received>=0&&now-received>1.5)clear();', '''        // Validate the entire snapshot before changing tracks or freshness.
        // Old generations must not evict an already respawned player.
        auto proposed=life_history;
        for(const auto& p:ps)
            if(p.id!=self&&!proposed.accept(p.id,p.binding,p.incarnation,p.alive,p.level))return;
        life_history=std::move(proposed);
        if(received>=0&&now-received>1.5)tracks.clear();''')
copyfile("ci/player_lifecycle_test.cpp","tests/player_lifecycle_test.cpp")
# The replica test previously reused an older binding after testing a newer
# one. Keep parser coverage but use the current identity for visual tests.
# Copy the updated regression fixtures after the earlier overlay copies.
copyfile("ci/replica_identity_test.cpp","tests/replica_identity_test.cpp")
copyfile("ci/network_interpolation_test.cpp","tests/network_interpolation_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_player_lifecycle_test tests/player_lifecycle_test.cpp)\nadd_test(NAME player_lifecycle COMMAND cst_player_lifecycle_test)\n")
copyfile("ci/PLAYER_LIFECYCLE_0785.md","ci-runtime/PLAYER_LIFECYCLE_0785.md")
print("CST 0.78.5 Player Lifecycle & Respawn source milestone applied")

# 0.78.6 NPC Movement Synchronization — source milestone only.
# Keep engine navigation, graph restrictions and the existing lease authority.
copyfile("ci/cst_npc_motion.hpp",root/"cst_npc_motion.hpp")
copyfile("ci/cst_npc_motion.hpp","tests/cst_npc_motion.hpp")
copyfile("ci/npc_motion_test.cpp","tests/npc_motion_test.cpp")
edit(follow,'bool CMovementManager::cst_follow(u32 vertex,const Fvector* exact)',
    '#include "cst_npc_motion.hpp"\n\nbool CMovementManager::cst_follow(u32 vertex,const Fvector* exact)')
edit(follow,'''    m_cst_vertex = vertex;
    m_cst_exact=exact!=nullptr;
    if(exact){
        m_cst_goal=*exact;''',
    '''    // A small same-cell update renews a live checked point without
    // shifting the goal after every new snapshot. Never retain it across
    // a path ownership change, an expired lease or an inaccessible point.
    const auto epoch=cst_ai_authority::current();
    const bool retain_exact=exact&&m_cst_exact&&
        m_path_type==MovementManager::ePathTypeLevelPath&&
        level_dest_vertex_id()==m_cst_vertex&&
        cst_npc_motion::retain_goal(m_cst_vertex==vertex,
            (m_cst_epoch==epoch||m_cst_epoch+1==epoch)&&
                cst_ai_authority::time_valid(m_cst_until,Device.dwTimeGlobal),
            ai().level_graph().inside(vertex,m_cst_goal)&&restrictions().accessible(m_cst_goal),
            exact->x-m_cst_goal.x,exact->y-m_cst_goal.y,exact->z-m_cst_goal.z);
    m_cst_vertex = vertex;
    m_cst_exact=exact!=nullptr;
    if(exact){
        if(!retain_exact)m_cst_goal=*exact;''')
edit(move_source,'#include "cst_ai_authority.hpp"',
    '#include "cst_ai_authority.hpp"\n#include "cst_npc_motion.hpp"')
edit(stalker_move,'#include "cst_ai_authority.hpp"',
    '#include "cst_ai_authority.hpp"\n#include "cst_npc_motion.hpp"')
edit(stalker_move,'    const bool cst_was_running=movement_type()==eMovementTypeRun;',
    '    const bool cst_was_moving=movement_type()!=eMovementTypeStand;\n    const bool cst_was_running=movement_type()==eMovementTypeRun;')
edit(stalker_move,'const bool reached=cst_ai_authority::position_aligned(at.x-goal->x,at.y-goal->y,at.z-goal->z,true);',
    'const bool reached=cst_npc_motion::reached(at.x-goal->x,at.y-goal->y,at.z-goal->z,cst_was_moving);')
edit(move_source,'cst_ai_authority::position_aligned(at.x-m_cst_goal.x,at.y-m_cst_goal.y,at.z-m_cst_goal.z,true)',
    'cst_npc_motion::path_settled(at.x-m_cst_goal.x,at.y-m_cst_goal.y,at.z-m_cst_goal.z)')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_motion_test tests/npc_motion_test.cpp)\nadd_test(NAME npc_motion COMMAND cst_npc_motion_test)\n")
copyfile("ci/NPC_MOVEMENT_0786.md","ci-runtime/NPC_MOVEMENT_0786.md")
print("CST 0.78.6 NPC Movement Synchronization source milestone applied")

# 0.78.7 NPC Animation Stabilization — source milestone only.
# The shared rest header includes the reviewed finite occurrence tracker.
for folder in (Path("src"),Path("engine"),root,Path("tests")):
    copyfile("ci/cst_finite_replay.hpp",folder/"cst_finite_replay.hpp")
copyfile("ci/npc_animation_test.cpp","tests/npc_animation_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_animation_test tests/npc_animation_test.cpp)\nadd_test(NAME npc_animation COMMAND cst_npc_animation_test)\n")
copyfile("ci/NPC_ANIMATION_0787.md","ci-runtime/NPC_ANIMATION_0787.md")
print("CST 0.78.7 NPC Animation Stabilization source milestone applied")

# 0.78.8 A-Life Performance — source milestone only.
# Keep complete registry traversal, ambiguity counts and original row budget.
copyfile("ci/cst_census_order.hpp",root/"cst_census_order.hpp")
copyfile("ci/cst_census_order.hpp","tests/cst_census_order.hpp")
copyfile("ci/census_order_test.cpp","tests/census_order_test.cpp")
edit(zone,'#include "cst_zone_mailbox.hpp"',
    '#include "cst_zone_mailbox.hpp"\n#include "cst_census_order.hpp"')
edit(zone,'''    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){
        auto rank=[](const auto& r){return r.kind=="squad"?0:r.free_movement?1:2;};
        if(rank(a)!=rank(b))return rank(a)<rank(b);
        return cst_zone::key(a)<cst_zone::key(b);
    });''',
    '''    cst_census_order::sort(rows,[](const auto& row){return cst_zone::key(row);});''')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_census_order_test tests/census_order_test.cpp)\nadd_test(NAME census_order COMMAND cst_census_order_test)\n")
copyfile("ci/ALIFE_PERFORMANCE_0788.md","ci-runtime/ALIFE_PERFORMANCE_0788.md")
print("CST 0.78.8 A-Life Performance source milestone applied")

# 0.78.9 Multiplayer Stability Review — source milestone only.
# Protect every peer in the current complete snapshot before updating history.
edit(remote,'''        auto proposed=life_history;
        for(const auto& p:ps)
            if(p.id!=self&&!proposed.accept(p.id,p.binding,p.incarnation,p.alive,p.level))return;''',
    '''        std::set<unsigned> present;
        for(const auto& p:ps)
            if(p.id!=self&&!present.insert(p.id).second)return;
        auto proposed=life_history;
        for(const auto& p:ps)
            if(p.id!=self&&!proposed.accept(p.id,p.binding,p.incarnation,p.alive,p.level,present))return;''')
copyfile("ci/cst_player_lifecycle.hpp","tests/cst_player_lifecycle.hpp")
copyfile("ci/multiplayer_stability_test.cpp","tests/multiplayer_stability_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_multiplayer_stability_test tests/multiplayer_stability_test.cpp)\nadd_test(NAME multiplayer_stability COMMAND cst_multiplayer_stability_test)\n")
copyfile("ci/MULTIPLAYER_STABILITY_0789.md","ci-runtime/MULTIPLAYER_STABILITY_0789.md")
print("CST 0.78.9 Multiplayer Stability Review source milestone applied")

# 0.79.0 Performance & Gameplay Stabilization — experimental release candidate.
# All earlier 0.78.x source milestones remain in the existing overlay chain.
edit("src/cst_server_browser.hpp",'version="0.78.0"','version="0.79.0"')
edit("src/cst_coop_menu.cpp","0.78.0","0.79.0",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.78.0",','row("CLEAR SKY TOGETHER 0.79.0",')
edit(hook,"[CST 0.78.0] frame hook active:","[CST 0.79.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.78.0","0.79.0")
old=Path("ci-runtime/CST_0.78.0_README.txt")
new=old.with_name("CST_0.79.0_README.txt")
text=old.read_text(encoding="utf-8")
if "0.78.0 - Stabilization Release" not in text:raise RuntimeError("Missing previous release README title")
new.write_text(text.replace("0.78.0 - Stabilization Release","0.79.0 - Performance & Gameplay Stabilization",1)+
    "\n0.79.0 EXPERIMENTAL: accumulated 0.78.1–0.78.9 source improvements. See PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md for the two-client validation plan. No gameplay or FPS certification. Use matching builds and backup saves.\n",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
s=p.read_text(encoding="utf-8")
if "0.78.0" not in s:raise RuntimeError("Missing current README version")
p.write_text(s.replace("0.78.0","0.79.0",1)+
    "\n0.79.0: исправления загрузки сохранений, интерполяции и анимаций игроков, жизненного цикла, движения и анимаций NPC, оптимизация переписи A-Life и длительных сессий. Экспериментальная версия, игровая проверка обязательна. См. PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md.\n",encoding="utf-8")
copyfile("ci/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md","ci-runtime/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md")
print("CST 0.79.0 Performance & Gameplay Stabilization source candidate applied")

# 0.79.1 Native Actor Reload Fix — source-only milestone.
# Actor() asserts g_actor before returning. Do not use it as a nullable
# probe, and do not release the reload gate just because the simulator returned.
edit(hook,'''        cst_runtime::world_ready()=(gate==0);
        cst_hud_frame_live=(gate==0)&&level.cst_hud_world.ready();''',
    '''        const bool cst_actor_ready=(gate==0)&&g_actor&&
            level.CurrentControlEntity()==g_actor&&!g_actor->getDestroy();
        if(level.cst_hud_world.observe_actor(cst_actor_ready))
            Msg("[CST reload] native actor ready; releasing cooperative gate");
        cst_runtime::world_ready()=cst_actor_ready&&level.cst_hud_world.ready();
        cst_hud_frame_live=cst_runtime::world_ready();''')
edit(hook,'if(talk.active&&g_pGameLevel&&Actor()&&replica.owner&&replica.level==talk.map){',
    'if(talk.active&&g_pGameLevel&&IsGameTypeSingle()&&g_actor&&replica.owner&&replica.level==talk.map){')
edit(hook,'npc->Position().distance_to_sqr(Actor()->Position())<=25.f){',
    'npc->Position().distance_to_sqr(g_actor->Position())<=25.f){')
edit(hook,'''        if(!request.active||request.target_name=="-"||!g_pGameLevel||!Actor()||
           Actor()->IsTalking()||request.map!=Level().name().c_str())return false;''',
    '''        if(!request.active||request.target_name=="-"||!g_pGameLevel||!IsGameTypeSingle()||!g_actor||
           g_actor->IsTalking()||request.map!=Level().name().c_str())return false;''')
edit(hook,'        Msg("[CST reload] begin: invalidate old world before object removal");',
    '        ::cst_talk_close();::cst_talk_choice_reset();\n        Msg("[CST reload] begin: invalidate old world before object removal");')
edit(root/"GamePersistent.cpp",
    '[CST reload] simulator restart returned; waiting for normal ready gate',
    '[CST reload] simulator restart returned; waiting for native actor and ready gate')
copyfile("ci/cst_hud_world.hpp","tests/cst_hud_world.hpp")
copyfile("ci/native_actor_reload_test.cpp","tests/native_actor_reload_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_native_actor_reload_test tests/native_actor_reload_test.cpp)\nadd_test(NAME native_actor_reload COMMAND cst_native_actor_reload_test)\n")
copyfile("ci/NATIVE_ACTOR_RELOAD_0791.md","ci-runtime/NATIVE_ACTOR_RELOAD_0791.md")
print("CST 0.79.1 Native Actor Reload Fix source milestone applied")

# 0.79.2 Guest Animation Recovery — source-only milestone.
# The canonical native visual uses checked per-part playback and bounded retry.
copyfile("ci/cst_animation_recovery.hpp",root/"cst_animation_recovery.hpp")
copyfile("ci/cst_animation_recovery.hpp","tests/cst_animation_recovery.hpp")
copyfile("ci/guest_animation_recovery_test.cpp","tests/guest_animation_recovery_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_guest_animation_recovery_test tests/guest_animation_recovery_test.cpp)\nadd_test(NAME guest_animation_recovery COMMAND cst_guest_animation_recovery_test)\n")
copyfile("ci/GUEST_ANIMATION_RECOVERY_0792.md","ci-runtime/GUEST_ANIMATION_RECOVERY_0792.md")
print("CST 0.79.2 Guest Animation Recovery source milestone applied")

# 0.79.3 NPC Animation Synchronization — source-only milestone.
# Existing 0.78.7 copies and npc_animation CTest now use the extended policy.
copyfile("ci/NPC_ANIMATION_SYNC_0793.md","ci-runtime/NPC_ANIMATION_SYNC_0793.md")
print("CST 0.79.3 NPC Animation Synchronization source milestone applied")

# 0.79.4 NPC Network Update Optimization — source-only milestone.
# Preserve negotiated single-bulk-per-pass budget and all existing deadlines.
copyfile("ci/cst_npc_bulk.hpp","src/cst_npc_bulk.hpp")
copyfile("ci/cst_npc_bulk.hpp","tests/cst_npc_bulk.hpp")
copyfile("ci/npc_bulk_test.cpp","tests/npc_bulk_test.cpp")
edit("src/bridge.cpp",'#include "cst_netopt.hpp"','#include "cst_netopt.hpp"\n#include "cst_npc_bulk.hpp"')
edit("src/bridge.cpp","cst_netopt::choose_bulk(Clock::now(),","cst_netopt::choose_npc_bulk(Clock::now(),")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_bulk_test tests/npc_bulk_test.cpp)\nadd_test(NAME npc_bulk_scheduling COMMAND cst_npc_bulk_test)\nset_tests_properties(npc_bulk_scheduling PROPERTIES TIMEOUT 120)\n")
copyfile("ci/NPC_NETWORK_UPDATE_0794.md","ci-runtime/NPC_NETWORK_UPDATE_0794.md")
print("CST 0.79.4 NPC Network Update Optimization source milestone applied")

# 0.79.5 NPC Position Reconciliation — source-only milestone.
# Catch-up thresholds live in the canonical authority policy. Preserve
# same-cell jitter suppression, but never keep a detail goal in another cell.
edit(move_source,'''            if(!restrictions().accessible(old)||cst_ai_authority::precise_goal_changed(
                old.x-m_cst_goal.x,old.y-m_cst_goal.y,old.z-m_cst_goal.z)){''',
    '''            const bool old_finite=std::isfinite(old.x)&&std::isfinite(old.y)&&std::isfinite(old.z);
            const bool old_inside=old_finite&&graph.inside(m_cst_vertex,old);
            const bool old_accessible=old_inside&&restrictions().accessible(old);
            if(cst_ai_authority::detail_goal_changed(old_inside,old_accessible,
                old.x-m_cst_goal.x,old.y-m_cst_goal.y,old.z-m_cst_goal.z)){''')
copyfile("ci/cst_ai_authority.hpp","tests/cst_ai_authority.hpp")
copyfile("ci/npc_position_test.cpp","tests/npc_position_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_npc_position_test tests/npc_position_test.cpp)\nadd_test(NAME npc_position_reconciliation COMMAND cst_npc_position_test)\nset_tests_properties(npc_position_reconciliation PROPERTIES TIMEOUT 120)\n")
copyfile("ci/NPC_POSITION_RECONCILIATION_0795.md","ci-runtime/NPC_POSITION_RECONCILIATION_0795.md")
print("CST 0.79.5 NPC Position Reconciliation source milestone applied")
