"""CST 0.65.5: checkpoint-based Join in Progress."""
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
# Use the same host-world condition as SERVERINFO. All checks run under
# world.mutex; a control reservation never registers a gameplay player.
edit(server,'pre.id||access_verb=="PREJOIN"||access_verb=="PREREAD"',
    'pre.id||access_verb=="PREJOIN"||access_verb=="PRELIVE"||access_verb=="PREREAD"')
edit(server,'else if(access_verb=="PREJOIN"){','else if(access_verb=="PREJOIN"||access_verb=="PRELIVE"){')
edit(server,'''                        if(!world.campaign.enabled()||world.disk.fault||!world.players.empty())
                            reply="ERR pre_unavailable";
                        else{
                            reply=cst_pre_room.join(pre.id,name);
                            if(pre.id)pre.name=name;
                        }''',
    '''                        if(!world.campaign.enabled()||world.disk.fault)
                            reply="ERR pre_unavailable";
                        else if(access_verb=="PRELIVE"){
                            const auto h=world.players.find(world.host);
                            const auto* actor=world.actor_registry.current(world.host);
                            const bool loaded=h!=world.players.end()&&actor&&actor->alive&&actor->map==h->second.level&&
                                !h->second.level.empty()&&h->second.name==world.campaign.meta().owner;
                            bool duplicate=false;
                            for(const auto& row:world.players)
                                if(cst_pre::canonical(row.second.name)==cst_pre::canonical(name))duplicate=true;
                            if(duplicate)reply="ERR pre_name";
                            else reply=cst_pre_room.join_live(pre.id,name,world.host,
                                world.checkpoint.published.empty()?0:world.checkpoint.revision,
                                static_cast<unsigned>(world.players.size()),loaded);
                            if(pre.id)pre.name=name;
                        }else if(!world.players.empty())reply="ERR pre_unavailable";
                        else{
                            reply=cst_pre_room.join(pre.id,name);
                            if(pre.id)pre.name=name;
                        }''')
edit(server,'''                        std::lock_guard<std::mutex> lock(world.mutex);
                        if(access_verb=="PREWAIT"||access_verb=="PRESEAL"){''',
    '''                        std::lock_guard<std::mutex> lock(world.mutex);
                        const auto live_h=world.players.find(world.host);
                        const auto* live_actor=world.actor_registry.current(world.host);
                        const bool live_loaded=world.campaign.enabled()&&!world.disk.fault&&
                            live_h!=world.players.end()&&live_actor&&live_actor->alive&&live_actor->map==live_h->second.level&&
                            !live_h->second.level.empty()&&live_h->second.name==world.campaign.meta().owner;
                        if(access_verb!="PREABORT"&&!cst_pre_room.live_context(pre.name,world.host,
                            world.checkpoint.published.empty()?0:world.checkpoint.revision,live_loaded)){
                            reply="ERR live_changed";
                        }else if(access_verb=="PREWAIT"||access_verb=="PRESEAL"){''')
edit(server,'''            const auto admission=cst_pre_room.admission(name,handoff);
            if(!admission.empty())return admission;''',
    '''            const auto admission=cst_pre_room.admission(name,handoff);
            if(!admission.empty())return admission;
            const auto live_h=world.players.find(world.host);
            const auto* live_actor=world.actor_registry.current(world.host);
            const bool live_loaded=!world.disk.fault&&live_h!=world.players.end()&&live_actor&&live_actor->alive&&
                live_actor->map==live_h->second.level&&!live_h->second.level.empty()&&
                live_h->second.name==world.campaign.meta().owner;
            if(!cst_pre_room.live_context(name,world.host,
                world.checkpoint.published.empty()?0:world.checkpoint.revision,live_loaded))
                return "ERR live_changed";''')
copyfile("ci/cst_live_join_test.cpp","tests/cst_live_join_test.cpp")
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_live_join_test tests/cst_live_join_test.cpp)\nadd_test(NAME join_in_progress COMMAND cst_live_join_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.4"','version="0.65.5"')
edit("src/cst_coop_menu.cpp","0.65.4","0.65.5",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.4",','row("CLEAR SKY TOGETHER 0.65.5",')
edit(hook,"[CST 0.65.4] frame hook active:","[CST 0.65.5] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.4","0.65.5")
old=Path("ci-runtime/CST_0.65.4_README.txt")
new=old.with_name("CST_0.65.5_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.4 - Shared Quest Progression","0.65.5 - Join in Progress",1)+"""

Join in Progress: a guest can reserve an active named campaign seat and
download its published checkpoint while the host remains in game.
The reservation is bound to the live host and checkpoint revision, and
must be sealed before admission. Not live native world cloning.
See JOIN_IN_PROGRESS_0655.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.4","0.65.5",1)+
    "\n0.65.5: вход гостя в активную кампанию по опубликованной контрольной точке.\n",encoding="utf-8")
copyfile("ci/JOIN_IN_PROGRESS_0655.md","ci-runtime/JOIN_IN_PROGRESS_0655.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.5 Join in Progress overlay applied")
