"""Static release gate: check overlay/test sources and generated build identity."""
import ast
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
workflow = (root / ".github/workflows/windows-build.yml").read_text(encoding="utf-8")
overlays = re.findall(r"^\s+python (ci/cst\d+\.py)\s*$", workflow, re.M)
expected = [103,104,110,120,130,140,150,151,155,160,161,162,163,164,165,166,167,168,
            170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,330,340,350,360,370,380,390,400,410,420,421,430,440,450,460,470,480,490,500,501,502,503,600,601,610,620,630,640,641,642,643,644,645,646,647,648,650,651,652,653,654,655,660]
assert overlays == [f"ci/cst{n}.py" for n in expected], "Unexpected overlay chain"
for path in sorted((root / "ci").glob("*.py")):
    ast.parse(path.read_text(encoding="utf-8-sig"), filename=str(path))
for name in re.findall(r"^\s+python (ci/[\w_]+\.py)(?:\s|$)", workflow, re.M):
    assert (root / name).is_file(), f"Missing workflow source: {name}"
assert (root / "Clear_Sky_Together_0.10.0_Cloud_Build.zip").is_file()
def expected_rest_source(name, expected_edits):
    """Reconstruct only the declared literal rest-animation patches.
    Never execute the overlay or relax exact generated-source comparison.
    """
    canonical = (root / "ci" / name).read_text(encoding="utf-8")
    overlay = ast.parse((root / "ci/cst660.py").read_text(encoding="utf-8"))
    changes = []
    for node in ast.walk(overlay):
        if not isinstance(node, ast.Call) or not isinstance(node.func, ast.Name) or node.func.id != "edit":
            continue
        if not node.args:
            continue
        target = node.args[0]
        if not (isinstance(target, ast.BinOp) and isinstance(target.op, ast.Div)
                and isinstance(target.left, ast.Name) and target.left.id in ("root", "folder")
                and isinstance(target.right, ast.Constant) and target.right.value == name):
            continue
        assert len(node.args) == 3 and not node.keywords, (name, node.lineno)
        old, new = map(ast.literal_eval, node.args[1:])
        assert isinstance(old, str) and isinstance(new, str) and old, (name, node.lineno)
        changes.append((node.lineno, old, new))
    assert len(changes) == expected_edits, (name, "unexpected rest patch count", len(changes))
    for line, old, new in sorted(changes):
        assert canonical.count(old) == 1, (name, "invalid rest patch", line)
        canonical = canonical.replace(old, new)
    return canonical

# Check patch anchors even in the initial source-only preflight.
expected_rest_adapter = expected_rest_source("cst_stalker_rest_animation.inc", 6)
expected_rest_header = expected_rest_source("cst_npc_rest_animation.hpp", 3)
if "--generated" in sys.argv:
    for name, marker in {
        "CMakeLists.txt": "VERSION 0.79.0",
        "src/server.cpp": "Clear Sky Together 0.79.0",
        "src/cst_gui.cpp": "0.79.0",
        "src/cst_launcher.cpp": "0.79.0",
        "upstream/src/xrGame/cst_engine_hook.hpp": "[CST 0.79.0] frame hook active:",
        "ci-runtime/CST_0.79.0_README.txt": "0.79.0",
    }.items():
        assert marker in (root / name).read_text(encoding="utf-8"), f"Wrong version: {name}"
    server = (root / "src/server.cpp").read_text(encoding="utf-8")
    status = server[server.index('if(probe>>verb&&verb=="SERVERINFO")'):server.index("return cst_browser::encode(info);")]
    assert status.index("status_lock(world.mutex)") < status.index("world.players.find"), "Unlocked SERVERINFO"
    assert "connections.load()>=cst_admin::socket_limit" in server, "Missing accept-side cap"
    assert 'op=="AUTHREAD"||op=="AUTHCOOP"' in server, "Missing authority handler"
    assert 'op=="NPCINFO"||op=="NPCPAGE"||op=="NPCEVENTS"' in server, "Missing NPC lifecycle handler"
    assert 'op=="CAMPAIGNSYNC"||op=="CAMPAIGNTASKS"||op=="CAMPAIGNACK"' in server, "Missing campaign revision handler"
    assert 'op=="CHARSTATUS"||op=="CHARREAD"||op=="CHARSAVE"' in server, "Missing character profile handler"
    assert "lab_connection.request(line)" in server, "Missing replication lab handler"
    assert 'op=="ALIFESHARED"' in server and 'op=="ALIFEPAGE"' in server, "Missing shared A-Life view"
    assert 'op=="SQUADINFO"' in server and 'op=="SQUADMEMBERS"' in server, "Missing shared squad view"
    assert 'op=="OBJECTRESERVE"' in server and 'op=="OBJECTCANCEL"' in server, "Missing object reservation protocol"
    assert 'op=="WORLDARCHIVE"' in server and "world.world_archive.attach(" in server, "Missing durable world archive"
    assert "effect_gate.accept(snapshot)" in (root / "upstream/src/xrGame/cst_dynamic_world_hook.inc").read_text(encoding="utf-8"), "Missing effective weather FX guard"
    assert "environment_gate.accept(" in (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8"), "Missing environment confirmation"
    assert "m_cst_native_npc=true" in (root / "upstream/src/xrGame/ui/UIMMShniaga.h").read_text(encoding="utf-8"), "Missing default NPC sync"
    assert "npc_bindings.update(" in (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8"), "Missing NPC binding gate"
    population_source=(root / "upstream/src/xrGame/cst_population.hpp").read_text(encoding="utf-8")
    population_hook=(root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8")
    assert "population_history.update(local,snapshot,now)" in population_hook
    assert "population_history.clear()" in population_hook
    assert "cst_ai_authority::SessionAuthority unified_authority;" in population_hook
    assert "unified_authority.accept(replica.owner,replica.revision,map,observed_at)" in population_hook
    assert "unified_authority.allows_offline(snapshot.owner,snapshot.census.scope," in population_hook
    assert "mailbox.configure(role,map,unified_offline,snapshot," in population_hook
    assert "unified_offline&&entity_replication,unified_authority.deadline()" in population_hook
    authority_mail=(root / "upstream/src/xrGame/cst_zone_mailbox.hpp").read_text(encoding="utf-8")
    assert "if(reconcile&&now>authority_deadline)return {};" in authority_mail
    assert "Clock::now()<=authority_deadline&&Clock::now()<=r.authority_deadline" in authority_mail
    assert "remote,entities,authority_deadline,request_epoch}" in authority_mail
    assert "authority_mailbox COMMAND cst_authority_mailbox_test" in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "if(unified_authority.clear())cst_zone::mailbox.reset();" in population_hook
    entity_policy=(root / "upstream/src/xrGame/cst_entity_replication.hpp").read_text(encoding="utf-8")
    entity_engine=(root / "upstream/src/xrGame/cst_entity_engine.inc").read_text(encoding="utf-8")
    assert "out.retire_humans.insert(key)" in entity_policy
    assert "issued_owner!=host.owner" in entity_policy
    assert "if(!candidate(found->second,local.scope))" in entity_policy
    assert "smart_cast<CSE_ALifeHumanStalker*>(o)||!cst_zone_free(m)" in entity_engine
    assert "human retirement deferred" in entity_engine
    assert "if(!host.owner||!host.revision||!out.ready)" in population_source
    assert "stable NPC missing/extra/displaced" in population_source
    assert "cst_npc_binding::state_eligible(here,host)" in (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8"), "Missing world convergence policy"
    assert "cst_ai_authority::revoke()" in (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8"), "Missing AI grant revocation"
    movement_hook = (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8")
    follow = (root / "upstream/src/xrGame/cst_npc_follow.inc").read_text(encoding="utf-8")
    assert 'if(native_npc&&host.kind=="npc")continue;' in movement_hook
    assert "cst_npc_binding::managed_route(here,host)" in movement_hook
    assert "npc->cst_host_idle(true,true)" in movement_hook
    assert "human_routes=%u parked=%u deferred=%u" in movement_hook
    assert "cst_ai_authority::route_lease_ms" in follow
    assert "destination_changed(level_dest_vertex_id(),vertex)" in follow
    dynamic_hook = (root / "upstream/src/xrGame/cst_dynamic_world_hook.inc").read_text(encoding="utf-8")
    preview = (root / "upstream/src/xrGame/cst_ground_preview.inc").read_text(encoding="utf-8")
    assert 'if(role==1)ground_preview_frame(' in dynamic_hook
    assert "reset_ground_previews();" in dynamic_hook
    assert "GroundPreview final: SpatialBase,RenderableBase" in preview
    assert "ground_view.update(" in preview and "ground_local_near(" in preview
    assert "const auto nearby_items=" in preview and "ground_view.update(host,nearby_items," in preview
    assert "const auto near=" not in preview, "Windows SDK macro collision in ground preview"
    assert "DestroyObject(" not in preview and "spawn_item(" not in preview
    assert "world_items_preview" in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    for folder in ("src", "upstream/src/xrGame"):
        assert (root / folder / "cst_world_items.hpp").is_file()
        assert (root / folder / "cst_dynamic_world.hpp").is_file()
        assert (root / folder / "cst_interactions.hpp").is_file()
    assert '#include "../src/cst_world_items.hpp"' in (root / "tests/world_items_test.cpp").read_text(encoding="utf-8")
    assert 'op=="COMBATINFO"' in server and 'op=="COMBATRECENT"' in server and "cst_combat_journal.observe(" in server, "Missing host state journal"
    assert "cst_entity_update(manager,registry,request,census,rows)" in (root / "upstream/src/xrGame/cst_zone_engine.hpp").read_text(encoding="utf-8"), "Missing native entity integration"
    assert 'op=="ACTORLIFE"' in server and "world.actor_registry.hide(id)" in server, "Missing actor lifecycle"
    assert 'op=="NATIVEGIVECHECK"' in server and "cst_native_transfer::preview(world.actor_registry" in server
    assert "d2<=9.0" in server
    assert "cst_native_transfer::Book native_give;" in server
    for op in ("NATIVEGIVEREQUEST","NATIVEGIVEDECIDE","NATIVEGIVEINBOX"):
        assert op in server
    transfer = (root / "src/cst_native_transfer.hpp").read_text(encoding="utf-8")
    assert "approval is not delivery" in transfer and "native_give_nonce_conflict" in transfer
    assert "Phase::Invalidated" in transfer and "Phase::Expired" in transfer
    contacts = (root / "upstream/src/xrGame/Level_Bullet_Manager.cpp").read_text(encoding="utf-8")
    assert "recognition.contacts(" in contacts and "CstOwnsPeerId(id,peer.handle.ticket)" in contacts
    assert "peer_hit?peer_contact.distance:distance" in contacts
    assert contacts.index("const float query_range=peer_hit?") < contacts.index("if(peer_hit){")
    assert "return false; // normal workload removal; no damage or native object event" in contacts
    assert (root / "src/cst_native_transfer.hpp").is_file()
    assert 'op=="NATIVEGIVESELECT"' in server and "native_give_item_changed" in server
    give_ui=(root / "upstream/src/xrGame/ui/cst_give_ui.inc").read_text(encoding="utf-8")
    give_inventory=(root / "upstream/src/xrGame/ui/UIActorMenuInventory.cpp").read_text(encoding="utf-8")
    assert "CstGiveOffer(item,tag-cst_give_offer_tag); return;" in give_inventory and "CstGiveAdd(item,b_show);" in give_inventory
    assert "choice.selection==displayed[index]" in give_ui and "nearby.front()" not in give_ui
    assert "NATIVEGIVESELECT2" in server and "world.delivery.work(" in server
    assert "NATIVEGIVESELECT3" in server and "world.native_give.request_direct(" in server
    assert "cst_give_client::select(choice.selection,true)" in give_ui
    assert "current.phase=Phase::Invalidated" in transfer
    assert "No item moved." in give_ui and 'r.phase=="offered"' in give_ui
    game=root/"upstream/src/xrGame"
    assert 'give_frame(level,*actor,now);' in (game/"cst_engine_hook.hpp").read_text(encoding="utf-8")
    assert "give_credit(level,actor,work,marker)" in (game/"cst_give_native.inc").read_text(encoding="utf-8")
    assert "scriptBinder.save(net_packet);" in (game/"GameObject.cpp").read_text(encoding="utf-8")
    give_bridge=(root / "src/bridge.cpp").read_text(encoding="utf-8")
    assert "give_gen!=inv_generation" in give_bridge and "cst_give_client::command(command)" in give_bridge
    assert 'access_verb=="PRECOMMIT"' in server, "Missing pre-session commit handler"
    assert 'access_verb=="PRETICKET"' in server and "cst_pre_room.admission(name,handoff)" in server, "Missing handoff admission"
    assert 'std::string(argv[1])!="127.0.0.1"||!slots' in server, "Missing loopback boundary"
    assert "CstPage(cst_native::Page" in (root / "upstream/src/xrGame/ui/UIMMShniaga.h").read_text(encoding="utf-8"), "Missing native menu pages"
    assert "beta_join_ok(ip)" in (root / "src/cst_coop_menu.cpp").read_text(encoding="utf-8"), "Missing beta join preflight"
    assert "socket_lease" not in server, "Redundant worker lease"
    assert "ERR campaign_host_reserved" in (root / "src/cst_campaign_catalog.hpp").read_text(encoding="utf-8"), "Missing named host slot reservation"
    assert 'version="0.79.0"' in (root / "src/cst_server_browser.hpp").read_text(encoding="utf-8")
    menu = (root / "upstream/src/xrGame/ui/UIMMShniaga.cpp").read_text(encoding="utf-8")
    assert "if(btn<0||btn>=BtnCount())return;" in menu, "Unchecked menu index"
    assert "if(!m_selected||m_selected_btn<0||m_selected_btn>=BtnCount())return;" in menu, "Unchecked menu selection"
    # Native menu overhaul: no visible consoles on the lobby's service path.
    handoff = (root / "src/cst_native_handoff.inc").read_text(encoding="utf-8")
    helper = (root / "src/cst_pre_helper.inc").read_text(encoding="utf-8")
    assert "CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT" in handoff
    assert "PROC_THREAD_ATTRIBUTE_HANDLE_LIST" in handoff
    assert "CREATE_NEW_CONSOLE" not in handoff and "CREATE_NEW_CONSOLE" not in helper
    assert helper.count("cst_native_spawn_service(") == 2, "Native room bypasses service launch"
    page = (root / "upstream/src/xrGame/ui/cst_native_page.inc").read_text(encoding="utf-8")
    assert "CstPageId::JoinSettings" in page and "CstAction::NpcSync" in page
    assert "CstAction::ConfirmStop" in page and "--native-stop" in page
    assert "CstAction::ConfirmReturn" in page and "CST_NATIVE_RETURN_EVENT" in page
    runtime_hook = (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8")
    assert "if(!cst_runtime::permit_start())return;" in runtime_hook
    assert "!::cst_profile_verified()" in runtime_hook
    assert "cst_runtime::controller().profile_invalid();" in runtime_hook
    assert "cst_runtime::world_ready()=cst_actor_ready&&level.cst_hud_world.ready();" in runtime_hook
    assert "level.cst_hud_world.observe_actor(cst_actor_ready)" in runtime_hook
    assert "level.CurrentControlEntity()==g_actor&&!g_actor->getDestroy()" in runtime_hook
    assert "cst_runtime::controller().bridge_started();" in runtime_hook
    assert "CstAction::RuntimeToggle" in page and "cst_runtime::controller().toggle()" in page
    level = (root / "upstream/src/xrGame/Level.cpp").read_text(encoding="utf-8")
    assert "cst_engine::shutdown();" in level
    locator_h = (root / "upstream/src/xrCore/LocatorAPI.h").read_text(encoding="utf-8")
    locator_cpp = (root / "upstream/src/xrCore/LocatorAPI.cpp").read_text(encoding="utf-8")
    locator_lab = (root / "upstream/src/xrCore/cst_locator_profile_lab.inc").read_text(encoding="utf-8")
    console = (root / "upstream/src/xrGame/console_commands.cpp").read_text(encoding="utf-8")
    assert "static bool cst_profile_alias_lab();" in locator_h
    assert '#include "cst_locator_profile_lab.inc"' in locator_cpp
    assert "CLocatorAPI locator;" in locator_lab and "locator.rescan_path(" in locator_lab
    assert "session.run(io,a,b,ready)" in locator_lab and "Result::ApplyFailed" in locator_lab
    assert "session.run(io,b,c,ready)" in locator_lab and "io.fail_refresh=true" in locator_lab
    switch_header = (root / "src/cst_profile_switch.hpp").read_text(encoding="utf-8")
    assert "class SessionTransition" in switch_header and "Result::RecoveryRequired" in switch_header
    assert (root / "ci-runtime/NATIVE_SEAMLESS_TRANSITION_0748.md").is_file()
    for operation in ("FS.append_path(", "FS.get_path(", "FS.rescan_path(", "FS._destroy(", "remove_all("):
        assert operation not in locator_lab
    assert 'CMD1(CCC_CST_Filesystem,"cst_fs_lab");' in console
    assert "CLocatorAPI::cst_profile_alias_lab()" in level
    consumer = (root / "upstream/src/xrGame/cst_save_consumer.inc").read_text(encoding="utf-8")
    storage = (root / "upstream/src/xrGame/alife_storage_manager.cpp").read_text(encoding="utf-8")
    wrapper = (root / "upstream/src/xrGame/saved_game_wrapper.cpp").read_text(encoding="utf-8")
    settings = (root / "upstream/src/xrEngine/cst_settings_consumer.inc").read_text(encoding="utf-8")
    startup = (root / "upstream/src/xrEngine/x_ray.cpp").read_text(encoding="utf-8")
    config = (root / "upstream/src/xrEngine/xr_ioc_cmd.cpp").read_text(encoding="utf-8")
    log = (root / "upstream/src/xrCore/log.cpp").read_text(encoding="utf-8")
    assert 'cst_last_save_owner.reconcile(cst_consumer_alias("$game_saves$"),name)' in consumer
    assert storage.count("    cst_remember_last_save();") == 2
    assert "cst_reconcile_last_save();" in menu and console.count("cst_reconcile_last_save();") == 2
    assert "cst_remember_last_save();" in console
    assert "if (!stream)\n        return false;\n    bool result = valid_saved_game(*stream);" in wrapper
    assert "cst_settings_owner.capture(cst_settings_root())" in settings
    assert "cst_settings_owner.matches(cst_settings_root())" in settings
    assert startup.index("    cst_capture_settings_owner();") < startup.index("Console->ExecuteScript(Console->ConfigFile)")
    assert "if (!xr_strlen(args) && !cst_default_config_write_allowed())" in config
    assert "cst_consumers::log_matches(directory,filename)" in log
    assert "cst_log_profile_state()" in level
    assert "runtime.deactivate(false,!hook.module&&!hook.tick&&!hook.stop)" in level
    assert "cst_runtime::controller().blocked())return;" in runtime_hook
    assert "cst_runtime::controller().note_shutdown(unloaded);" in runtime_hook
    assert "cst_hud_frame_live=cst_runtime::world_ready();" in runtime_hook
    assert "add_test(NAME native_actor_reload " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "tests/cst_hud_world.hpp").read_bytes() == (root / "upstream/src/xrGame/cst_hud_world.hpp").read_bytes()
    assert (root / "ci-runtime/NATIVE_ACTOR_RELOAD_0791.md").is_file()
    assert "if(level.cst_hud_world.replication_blocked()){" in runtime_hook
    assert "native_scope_level!=&Level()||native_scope_server!=Level().Server" in runtime_hook
    assert "cst_reload::accept_pose(pose_generation,world_generation,hide_pending,!p.empty())" in give_bridge
    assert "pose_generation=world_generation;" in give_bridge
    assert (root / "ci-runtime/CRASH_SAVE_RELOAD_0781.md").is_file()
    assert "add_test(NAME save_reload_guard " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert 'cst_shutdown::write("CST HUD disabled before shutdown");' in runtime_hook
    assert runtime_hook.count('new CGameFont("hud_font_medium")') == 1
    acquire = runtime_hook.split("bool acquire_hud_font(){",1)[1].split("void native_draw()",1)[0]
    assert acquire.index("!cst_hud_frame_live||!g_pGameLevel||!Level().cst_hud_world.ready()") < acquire.index("new CGameFont")
    for entry in ("void native_draw(){", "void render_labels(){"):
        draw = runtime_hook.split(entry,1)[1].split("\n    }",1)[0]
        assert draw.index("if(!acquire_hud_font())return;") < draw.index("font->")
    game_root = root / "upstream/src/xrGame"
    level_start = (game_root / "Level_start.cpp").read_text(encoding="utf-8")
    quick_load = (game_root / "GamePersistent.cpp").read_text(encoding="utf-8")
    assert level_start.index("cst_hud_world.begin_load()") < level_start.index("cst_hud_world.finish_load()")
    assert level_start.rindex("DestroyLevel(",0,level_start.index("cst_hud_world.finish_load()")) < level_start.index("CurrentGameUI()->OnConnected()") < level_start.index("cst_hud_world.finish_load()")
    assert "CLevel::net_Stop()\n{\n    cst_hud_world.stop();" in (game_root / "Level_network.cpp").read_text(encoding="utf-8")
    assert "CLevel::~CLevel()\n{\n    cst_hud_world.stop();" in level
    assert "CGamePersistent::OnAppEnd()\n{\n    CstHudWorld::end_app();\n    cst_release_hud();" in quick_load
    assert quick_load.index("cst_hud_world.begin_reload()") < quick_load.index("game->restart_simulator(saved_name)") < quick_load.index("cst_hud_world.finish_reload()")
    follow_source=(root / "upstream/src/xrGame/cst_npc_follow.inc").read_text(encoding="utf-8")
    assert "m_cst_local_vertex=u32(-1); // no stale destination to restore" in follow_source
    assert '[CST NPC route reject]' in follow_source
    assert "restrictions().accessible(vertex)" in follow_source
    assert "cst_follow(vertex,&goal)" in movement_hook
    assert "restrictions().accessible(*exact)" in follow_source
    assert "m_cst_exact=false;" in follow_source
    assert "detail().set_dest_position(m_cst_local_detail)" in follow_source
    movement_source=(root / "upstream/src/xrGame/movement_manager.cpp").read_text(encoding="utf-8")
    assert "if(m_cst_exact&&cst_follow_active())" in movement_source
    assert "detail().set_dest_position(m_cst_goal)" in movement_source
    assert movement_source.index('#include "cst_ai_authority.hpp"') < movement_source.index("cst_ai_authority::detail_goal_changed("), "AI authority header must precede its first use"
    assert "old_finite&&graph.inside(m_cst_vertex,old)" in movement_source
    assert "old_inside&&restrictions().accessible(old)" in movement_source
    assert "cst_ai_authority::detail_goal_changed(old_inside,old_accessible," in movement_source
    builder = (game_root / "level_path_builder.h").read_text(encoding="utf-8")
    submit = builder.split("void register_to_process()",1)[1].split("void process_impl()",1)[0]
    assert "m_retry.enqueue(Device.dwTimeGlobal,time_to_wait_after_fail,m_object->m_wait_for_distributed_computation" in submit
    assert "Device.seqParallel.push_back(" in submit and " = true;" not in submit
    callback = builder.split("    void process()",1)[1].split("    IC void remove()",1)[0]
    assert callback.index("m_object->build_level_path();") < callback.index("m_object->m_wait_for_distributed_computation = false;")
    detail_builder = (game_root / "detail_path_builder.h").read_text(encoding="utf-8")
    detail_job = detail_builder.split("void process_impl(",1)[1].split("    void process()",1)[0]
    assert detail_job.index("m_object->on_build_path();") < detail_job.index("m_object->m_wait_for_distributed_computation = false;")
    assert "if(m_cst_pending_vertex!=u32(-1)||m_cst_vertex!=u32(-1))cst_expire_follow();" in movement_source
    current_move = (game_root / "stalker_movement_manager_base.cpp").read_text(encoding="utf-8")
    update = current_move.split("    m_current = m_target;",1)[1].split("    update(m_current);",1)[0]
    assert "if(const auto* goal=cst_exact_goal())" in update and "m_current.desired_position(goal)" in update
    assert "m_current.m_movement_type=eMovementTypeWalk" in update and "m_target." not in update
    assert "if(restore)set_path_type(m_cst_local_path)" in follow_source and "cst_follow(vertex,&at)" in movement_hook
    assert "if(replica.revision!=prior_revision)npc_scan=now;" in movement_hook
    assert "cst_rest_continue(host.detail.rest_cycle))++rest_continued" in movement_hook
    assert "[CST NPC position]" in movement_hook
    assert runtime_hook.index("if(stop) stop();") < runtime_hook.index("FreeLibrary(module)")
    assert "CstAction::ConfirmDeactivate" in page and "cst_runtime_deactivate()" in page
    panel = (root / "upstream/src/xrGame/ui/cst_native_panel.inc").read_text(encoding="utf-8")
    assert "CstPanelOpen()" in panel and "CstPanelMouse(" in panel and "CstPanelClose();" in menu
    assert "CstPanelLayout();" in page and "CstPanelRefresh();" in page
    assert "m_view->Show(true)" in panel and "m_shniaga->Show(false)" in panel
    assert "m_shniaga->Show(m_cst_native_old_shniaga)" in panel
    assert "item->SetTextComplexMode(false)" in panel and "item->EnableHeading(false)" in panel
    assert "m_view->GetVertFlip()" in page and "cst_lobby_table::insertion_index(i,count,reverse)" in page
    assert "cst_table_static(" not in page and "m_view->AddWindow(m_cst_table_" not in page
    assert 'if(selected)label="> "+label;' in panel
    assert (root / "ci-runtime/NATIVE_MENU_REPAIR_0765.md").is_file()
    assert "menu_fill.dds" not in panel and "CreateShader(" not in panel
    assert "m_sound->whell_Click();" in menu and "m_view->ScrollToWindow(m_selected)" in menu
    assert "cst_menu_language(m_buttons)" in page and "WideCharToMultiByte" in page
    assert (root / "ci-runtime/NATIVE_CLEAR_SKY_MENU_0763.md").is_file()
    assert menu.count("else if(m_page==epi_cst)return static_cast<int>(m_cst_rows.size());")==1
    assert "else if(m_page==epi_cst)return static_cast<int>(m_cst_buttons.size());" not in menu
    assert "CstTableSetup();" in page and "CstTableRefresh();" in page
    assert "CstTableReset();m_page=epi_cst;m_view->Clear();" in page
    assert "CstTableReset();m_view->Clear();" in panel
    assert "cst_lobby_table::server(" in page and "cst_lobby_table::member(" in page
    assert (root / "ci-runtime/NATIVE_MULTIPLAYER_LOBBY_0764.md").is_file()
    worker = (root / "src/cst_launcher.cpp").read_text(encoding="utf-8")
    assert "supervised&&code==0&&WaitForSingleObject(return_event.value,0)" in worker
    assert "CloseHandle(lock.value);lock.value=INVALID_HANDLE_VALUE;" in worker
    assert "CST_NATIVE_TRANSITION" in handoff and "CST_NATIVE_RETURN_EVENT" in worker
    assert "cst_transition::WorkerGate stage;" in worker and "if(!stage.wait())" in worker
    assert worker.index("cst_profile::preflight_layout(root,checked_role)") < worker.index("fs::create_directories(lock_dir)")
    assert worker.index("cst_profile::isolated_directories(root,checked_role,checked_paths)") < worker.index("if(!stage.wait())")
    assert helper.index("stage.prepared(game,old)") < helper.index('pre_output("COMMIT_OK")') < helper.index("stage.release()")
    boot = (root / "upstream/src/xrGame/cst_campaign_boot_engine.inc").read_text(encoding="utf-8")
    main_menu = (root / "upstream/src/xrGame/MainMenu.cpp").read_text(encoding="utf-8")
    assert 'access_verb=="PREPLAN"' in server and 'cst_pre_room.authorize_transfer(pre.id,pre.name,ticket)' in server
    assert 'link.exchange("PREPLAN "+ticket,reply)' in helper
    assert "boot.revision!=info.info.checkpoint" in helper
    assert 'access_verb=="PREGET"' in server and "cst_boot::chunk_reply(save.published" in server
    assert "cst_boot::append_chunk(boot,reply,bytes)" in helper
    assert worker.index("cst_boot::install(paths[1],plan") < worker.index("if(!stage.wait())")
    assert 'read_env("CST_BOOT_FILE")' in boot
    assert 'if(!stage.active){SetEnvironmentVariableW(L"CST_BOOT_PLAN",nullptr);SetEnvironmentVariableW(L"CST_BOOT_NEW",nullptr);}' in worker
    assert "cst_boot_cached_checkpoint())return;" in main_menu
    assert "cst_boot_finished=true" in boot and "cst_cached_engine_save(name,plan)" in boot
    assert "cst_profile_verified()" in boot and "cst_boot::matches(plan,bytes)" in boot
    assert '"/single/alife/load)"' in boot
    assert "fresh_local_campaign=m==Mode::Create;" in helper
    assert "cst_boot::request_new(boot,fresh_local_campaign,m==Mode::Create," in helper
    assert "self==view.host&&name==info.info.host" in helper
    assert "cst_boot::start_action(plan,std::string(new_marker,new_marker+fresh),host)" in worker
    assert "action==cst_boot::StartAction::Refuse" in worker
    assert 'const bool host=cst_runtime::read_env("CST_RUNTIME_PROFILE")=="lan_host"' in boot
    assert boot.index("if(action==cst_boot::StartAction::NewHost)") < boot.index('Console->Execute("start server(all/single/alife/new) client(localhost)")')
    assert boot.count('Console->Execute("start server(all/single/alife/new) client(localhost)")') == 1
    assert "if(action==cst_boot::StartAction::Manual)" in boot
    first = (root / "upstream/src/xrGame/cst_first_save_engine.inc").read_text(encoding="utf-8")
    transfer = (root / "src/cst_checkpoint_bridge.inc").read_text(encoding="utf-8")
    assert 'op=="FIRSTCHECKPOINT"' in server and 'ERR first_checkpoint_exists' in server
    scene_hook = (root / "upstream/src/xrGame/cst_engine_hook.hpp").read_text(encoding="utf-8")
    scene_script = (root / "upstream/src/xrGame/level_script.cpp").read_text(encoding="utf-8")
    scene_bridge = (root / "src/cst_cutscene_bridge.inc").read_text(encoding="utf-8")
    assert 'op=="CUTSCENE"||op=="CUTSCENEREAD"' in server
    assert "cutscene.update(id,world.host,sample)" in server
    assert scene_script.count("cst_camera_started(fn,id,e);") == 1
    assert "cst_cutscene::compare(view,local)" in scene_hook
    assert "generation==cst_scene.generation" in scene_bridge
    camera_native = (root / "upstream/src/xrGame/ActorEffector.cpp").read_text(encoding="utf-8")
    camera_capture = (root / "upstream/src/xrGame/cst_cutscene_capture.inc").read_text(encoding="utf-8")
    camera_api = (root / "src/cst_cutscene_api.inc").read_text(encoding="utf-8")
    assert "cst_camera_follow_apply(m_cam_info,this,local_absolute);" in camera_native
    assert "m_EffectorsCam_added_deffered" in camera_native
    assert "cst_camera_follow_update(world_role()==1,view)" in scene_hook
    assert "::cst_camera_follow_reset();" in scene_hook
    assert "local->second.level!=view.scene.pose.map" in server
    assert "cst_cutscene::playback_lease" in camera_api
    assert "bool cst_follow_enabled=false;" in camera_capture
    assert "cst_cutscene::may_follow(" in camera_capture
    talk_native = (root / "upstream/src/xrGame/ui/UITalkWnd.cpp").read_text(encoding="utf-8")
    talk_capture = (root / "upstream/src/xrGame/cst_dialogue_capture.inc").read_text(encoding="utf-8")
    assert "Actor()" not in talk_capture
    assert "Actor()" not in give_ui
    assert "!g_actor" in talk_capture
    assert "::cst_talk_close();::cst_talk_choice_reset();" in runtime_hook
    talk_bridge = (root / "src/cst_dialogue_bridge.inc").read_text(encoding="utf-8")
    assert 'op=="DIALOGUE"||op=="DIALOGUEREAD"||op=="DIALOGUEGUEST"' in server
    assert "guest_hold.update(id,world.host,sample)" in server
    assert "guest_dialogue_request()" in scene_hook and "guest_dialogue_hold(view.talk)" in scene_hook
    assert 'if(op=="DIALOGCHOICE")' in server
    assert "cst_dialogue::choice_fields(clicked)" in talk_bridge
    assert "peer_choice.choice.text" in scene_hook and "Device.dwWidth" in scene_hook
    assert "cst_talk_clicked(cst_topic_selected?m_pCurrentDialog->DialogCaption():m_pCurrentDialog->GetPhraseText(phrase_id));" in (root/"upstream/src/xrGame/ui/UITalkWnd.cpp").read_text(encoding="utf-8")
    assert "if(settled&&ai().get_level_graph())" in movement_hook
    assert "++rest_braked;" in movement_hook and "++rest_rejected;" in movement_hook
    assert "host.detail.locomotion?host.detail.stance:0,1,true);" in movement_hook
    assert (root / "ci-runtime/NPC_BEHAVIOR_STABILIZATION_0766.md").is_file()
    remote_visual = (root / "upstream/src/xrGame/cst_native_remote_object.inc").read_text(encoding="utf-8")
    assert "actor.inventory().ActiveItem()" in remote_visual and "hud->IsHidden()" in remote_visual
    assert "update_held(observed.held);" in remote_visual and "attachments_.clear();clear_held();" in remote_visual
    assert "row.first!=held_section_" in remote_visual
    assert "cst_attachment::held(*actor)" in movement_hook
    assert "cst_attachment::torch_on(*actor)" in movement_hook
    assert "torch->torch_active()" in remote_visual and "ItemFromSlot(TORCH_SLOT)" in remote_visual
    observed_attachments = remote_visual.split("inline std::string observe(const CActor& actor)",1)[1].split("class CstRemotePlayerObject",1)[0]
    assert observed_attachments.index("ItemFromSlot(TORCH_SLOT)") < observed_attachments.index("actor.attached_objects()")
    assert "ordered.emplace_back(section.c_str())" in observed_attachments
    assert "attachment_list(ordered)" in observed_attachments
    assert "[CST attachment visual]" in remote_visual
    publish = remote_visual.split("bool publish(CLevel& level)", 1)[1].split("bool owns_reservation(", 1)[0]
    assert publish.index("adopted_=true;") < publish.index("update_torch();")
    apply_pose = remote_visual.split("bool apply_pose(const Pose& p)", 1)[1].split("void net_Destroy()", 1)[0]
    assert apply_pose.index("torch_on_=p.alive&&observed.torch_on;") < apply_pose.index("if(adopted_)") < apply_pose.index("update_torch();")
    assert "if(!torch_on_){clear_torch();return;}" in remote_visual
    assert "torch_fill_->set_type(IRender_Light::POINT)" in remote_visual
    assert "torch_fill_->set_active(true)" in remote_visual
    assert "torch_fill_->set_active(false)" in remote_visual and "torch_fill_.destroy()" in remote_visual
    assert "update_attachment(observed.attachments,observed.torch_on)" in apply_pose
    assert 'LL_BoneID(pSettings->r_string(section,"light_trace_bone"))' in remote_visual
    assert "item.trace_bone,item.trace_visible,torch_on)" in remote_visual
    assert "torch_light_->set_active(false)" in remote_visual and "torch_light_.destroy()" in remote_visual
    assert apply_pose.index("previous_cycle_=desired;pose_cycle_initialized_=true;") < apply_pose.index("update_torso(") < apply_pose.index("anim->UpdateTracks()")
    assert 'actor_bone(*skeleton,one_hand?"weapon_bone2":"weapon_bone1")' in remote_visual
    assert "cst_equipment::held_transform(held_.transform,hand,guide,XFORM(),held_.offset)" in remote_visual
    assert "appearance_cache_.read(p.appearance,cst_equipment::parse_presentation,reused)" in apply_pose
    assert "if(!cached)return false;" in apply_pose
    assert "cst_remote_perf::same_keys(desired,attachments_)" in remote_visual
    assert "std::set<std::string> wanted(desired.begin(),desired.end())" not in remote_visual
    assert apply_pose.index("anim->UpdateTracks()") < apply_pose.index("cst_remote_perf::force_bones(") < apply_pose.index("bones->CalculateBones();")
    assert "report_pose_perf(pose_started);" in apply_pose
    assert "motion_filter_.accept_buffered({p.x,p.y,p.z,p.yaw},pose_started)" in apply_pose
    assert "motion_filter_.update(" not in apply_pose
    player_buffer = (root / "src/remote_players.hpp").read_text(encoding="utf-8")
    assert 'a.appearance!=b.appearance' not in player_buffer
    assert 'a.appearance.find_first_of("@+%~")' in player_buffer
    assert 'a.binding!=b.binding||a.incarnation!=b.incarnation' in player_buffer
    assert 't.playhead+1.25*dt' in player_buffer
    assert 'std::clamp(now-t.delay,q.front().time,q.back().time)' in player_buffer
    assert "add_test(NAME network_interpolation " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "add_test(NAME player_animation " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "add_test(NAME guest_animation_recovery " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "upstream/src/xrGame/cst_animation_recovery.hpp").read_bytes() == (root / "tests/cst_animation_recovery.hpp").read_bytes()
    assert "cst_animation_recovery::play_parts(MAX_PARTS" in apply_pose
    assert "locomotion_retry_.due(seconds)" in apply_pose and "locomotion_retry_.result(seconds,!retry_needed)" in apply_pose
    assert "torso_retry_.due(seconds)" in remote_visual and "torso_retry_.result(seconds,played)" in remote_visual
    assert "locomotion_retry_.clear();torso_retry_.clear();" in remote_visual
    assert (root / "ci-runtime/GUEST_ANIMATION_RECOVERY_0792.md").is_file()
    assert "add_test(NAME player_lifecycle " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "add_test(NAME npc_motion " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert "add_test(NAME npc_animation " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    for directory in ("src","engine","upstream/src/xrGame","tests"):
        assert (root / directory / "cst_finite_replay.hpp").read_bytes() == (root / "ci/cst_finite_replay.hpp").read_bytes()
    assert (root / "ci-runtime/NPC_ANIMATION_0787.md").is_file()
    zone_source=(root / "upstream/src/xrGame/cst_zone_engine.hpp").read_text(encoding="utf-8")
    assert "cst_census_order::sort(rows," in zone_source
    assert "return cst_zone::key(a)<cst_zone::key(b);" not in zone_source
    assert (root / "upstream/src/xrGame/cst_census_order.hpp").read_bytes() == (root / "tests/cst_census_order.hpp").read_bytes()
    assert "add_test(NAME census_order " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "ci-runtime/ALIFE_PERFORMANCE_0788.md").is_file()
    assert "cst_npc_motion::retain_goal(" in follow_source
    assert "cst_npc_motion::path_settled(" in movement_source
    assert "cst_npc_motion::reached(" in (root / "upstream/src/xrGame/stalker_movement_manager_base.cpp").read_text(encoding="utf-8")
    assert (root / "upstream/src/xrGame/cst_npc_motion.hpp").read_bytes() == (root / "tests/cst_npc_motion.hpp").read_bytes()
    assert (root / "ci-runtime/NPC_MOVEMENT_0786.md").is_file()
    assert "life_history=std::move(proposed);" in player_buffer
    assert "proposed.accept(p.id,p.binding,p.incarnation,p.alive,p.level,present)" in player_buffer
    assert "present.insert(p.id).second" in player_buffer
    assert (root / "src/cst_player_lifecycle.hpp").read_bytes() == (root / "tests/cst_player_lifecycle.hpp").read_bytes()
    assert "add_test(NAME multiplayer_stability " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "ci-runtime/MULTIPLAYER_STABILITY_0789.md").is_file()
    assert (root / "ci-runtime/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md").is_file()
    assert not (root / "ci-runtime/CST_0.78.0_README.txt").exists()
    assert '0.79.0' in (root / "ci-runtime/CST_README.txt").read_text(encoding="utf-8")
    assert "life_history.clear();" in player_buffer
    assert (root / "ci-runtime/PLAYER_LIFECYCLE_0785.md").is_file()
    assert (root / "src/cst_player_animation.hpp").read_bytes() == (root / "upstream/src/xrGame/cst_player_animation.hpp").read_bytes()
    assert (root / "ci-runtime/PLAYER_ANIMATION_0784.md").is_file()
    assert (root / "ci-runtime/NETWORK_INTERPOLATION_0783.md").is_file()
    assert "[CST perf remote]" in remote_visual
    assert "appearance_cache_.clear();" in remote_visual.split("void net_Destroy()",1)[1]
    for folder in ("src","upstream/src/xrGame"):
        assert (root / folder / "cst_remote_frame_budget.hpp").read_bytes() == (root / "ci/cst_remote_frame_budget.hpp").read_bytes()
    assert "add_test(NAME remote_frame_budget " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "ci-runtime/ENGINE_PERFORMANCE_0782.md").is_file()
    assert "def->bone_or_part!=part" in remote_visual and "cycle!=torso_cycle_" in remote_visual
    assert "[CST remote torch]" in remote_visual
    assert "clear_torch();remove_recognition();" in remote_visual
    assert "clear_torch();clear_attachment();actor_state_={};" in remote_visual
    assert (root / "ci-runtime/NATIVE_PLAYER_EQUIPMENT_FIX_0767.md").is_file()
    assert "confirmed.rest_confirmed.count(match.host_id)" in movement_hook
    animation = (root / "upstream/src/xrGame/cst_stalker_rest_animation.inc").read_text(encoding="utf-8")
    # Verify the native adapter and exercise flag policy in npc_binding_test.
    assert "ID_Cycle_Safe" in animation
    assert animation == expected_rest_adapter, "Generated rest adapter differs from reviewed overlay result"
    assert "m_cst_rest_wait_fresh=true;" in animation
    assert "cst_rest_animation::retain_interrupted_grant(" in animation
    assert "m_cst_rest_replay.accepted_phase():phase;" in animation
    assert "cst_rest_animation::same_loop_handover(m_cst_rest_name,next," in animation
    assert "blend&&blend->channel==0&&!blend->Callback" in animation
    handover=animation.split("bool CStalkerAnimationManager::cst_rest_continue(",1)[1].split("void CStalkerAnimationManager::cst_rest_reset(",1)[0]
    assert "m_cst_rest_epoch+1!=epoch" in handover
    assert "cst_ai_authority::time_valid(m_cst_rest_until,now)" in handover
    assert "m_cst_rest_until=" not in handover
    assert "cst_native_transition_pending()" in handover and "cst_rest_motion_ready()" in handover
    assert (root / "ci-runtime/NPC_ANIMATION_SYNC_0793.md").is_file()
    npc_bulk_bridge=(root / "src/bridge.cpp").read_text(encoding="utf-8")
    assert npc_bulk_bridge.count("cst_netopt::choose_npc_bulk(Clock::now(),")==1
    assert "cst_netopt::choose_bulk(Clock::now()," not in npc_bulk_bridge
    assert '#include "cst_npc_bulk.hpp"' in npc_bulk_bridge
    assert "std::array<Clock::time_point,3>{next_world,next_zone,next_dynamic}" in npc_bulk_bridge
    for channel in range(3):
        assert f"bulk_choice=={channel}" in npc_bulk_bridge
    assert (root / "src/cst_npc_bulk.hpp").read_bytes() == (root / "tests/cst_npc_bulk.hpp").read_bytes() == (root / "ci/cst_npc_bulk.hpp").read_bytes()
    assert "add_test(NAME npc_bulk_scheduling " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "ci-runtime/NPC_NETWORK_UPDATE_0794.md").is_file()
    assert (root / "tests/cst_ai_authority.hpp").read_bytes() == (root / "upstream/src/xrGame/cst_ai_authority.hpp").read_bytes() == (root / "ci/cst_ai_authority.hpp").read_bytes()
    assert "add_test(NAME npc_position_reconciliation " in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    assert (root / "ci-runtime/NPC_POSITION_RECONCILIATION_0795.md").is_file()
    assert "object().cst_rest_parked()," in animation
    flags = "(def->flags&{})!=0"
    flag_args = ",".join(flags.format(f) for f in ("esmStopAtEnd", "esmFX", "esmRootMover", "esmNoMix"))
    assert "definition_allowed(name," + flag_args + ")" in "".join(animation.split())
    assert "LL_MotionsSlot(" in animation and "slot.motion_map()" in animation
    assert "->LL_MotionDefName_dbg(" not in animation
    assert "cst_rest_animation::correction" in animation and "m_cst_rest_phase_pending=false" in animation
    assert "cst_rest_animation::definition_allowed" in animation
    assert "cst_rest_animation::rest_motion_ready(" in animation
    assert "movement.target_movement_type()==MonsterSpace::eMovementTypeStand" in animation
    assert "cst_rest_animation::native_seated_agreement" in animation
    assert "cst_rest_animation::terminal_seated_hold" in animation
    assert "result=native_seated_agreement" in animation
    assert "result=terminal_seated_hold" in animation
    assert "result=released reason=%s" in animation
    assert "local_script_owner" in animation and "local_global_selector" in animation
    assert "m_cst_rest_replay.finish();" in animation and "m_cst_rest_replay.blocked()" in animation
    assert "if(new_occurrence&&m_cst_rest_playing)" in animation
    assert "m_cst_rest_pair.reset();m_cst_rest_pair.global_animation(true);" in animation
    assert "const bool mix=cst_rest_animation::mix_rest(first," in animation
    assert "[CST NPC rest sample]" in animation and "[CST NPC rest receive]" in animation
    assert "result=no_playback" in animation
    assert "cst_live_rest_blend" in animation
    # The same pure helper may be included via both src and engine paths.
    for name in ("cst_npc_rest_animation.hpp", "cst_npc_props.hpp", "cst_npc_audio.hpp"):
        guard = name.upper().replace(".HPP", "_HPP_INCLUDED")
        canonical = (root / "ci" / name).read_text(encoding="utf-8")
        assert canonical.startswith("#ifndef " + guard + "\n#define " + guard + "\n"), name
        expected_source = expected_rest_header if name == "cst_npc_rest_animation.hpp" else canonical
        for directory in ("src", "engine", "upstream/src/xrGame"):
            assert (root / directory / name).read_text(encoding="utf-8") == expected_source, (directory, name)
    assert "confirmed.script_visual" in movement_hook and "activity_eligible(local,remote)" in movement_hook
    assert "activity_visual=%u" in movement_hook and "[CST NPC activity]" in animation
    assert "confirmed.props_visual" in movement_hook and "props_eligible(local,remote)" in movement_hook
    props_native = (root / "upstream/src/xrGame/cst_npc_props_native.inc").read_text(encoding="utf-8")
    assert "cst_prop_permitted(section)" in props_native and "LL_GetTransform(row.bone)" in props_native
    assert "model_Delete(row.visual)" in props_native and "if(duplicate)continue;" in props_native
    assert (root / "ci-runtime/NATIVE_NPC_ATTACHMENTS_0753.md").is_file()
    audio_native = (root / "upstream/src/xrGame/cst_npc_audio_native.inc").read_text(encoding="utf-8")
    assert "cst_audio_observe()" in movement_hook and "audio_visual=%u" in movement_hook
    assert "cst_audio_grant(replica.owner,remote.detail.audio)" in movement_hook
    assert "confirmed.plan(match.host_id)" in movement_hook
    assert "confirmed.plan(visual.host_id)" in movement_hook
    assert "plan->animation" in movement_hook and "plan->props" in movement_hook and "plan->audio" in movement_hook
    assert "authority=host_state_machine states=%u changes=%u activated=%u retired=%u rebound=%u rest_braked=%u rest_granted=%u rest_rejected=%u rest_waiting=%u" in movement_hook
    assert "current_instance(*plan,local,remote)" in movement_hook
    native_apply = movement_hook.split("const auto* plan=confirmed.current_plan(here,host);", 1)[1]
    guard = native_apply.index('(host.kind=="npc"&&!plan)')
    for effect in ("owner->cst_set_game_name(", "owner->cst_apply_rank_reputation(",
                   "npc->cst_apply_health(", "const auto authority=plan->mode;"):
        assert guard < native_apply.index(effect), effect
    binding_header = (root / "upstream/src/xrGame/cst_npc_binding.hpp").read_text(encoding="utf-8")
    assert "rev-revision>3||now-sampled>std::chrono::milliseconds(cst_ai_authority::route_lease_ms)" in binding_header
    assert "gap_history_cleared" in binding_header and "gap=%llu age_ms=%lld history_reset=%u" in movement_hook
    assert "!it->second.human||!it->second.host_instance||!it->second.local_instance||!it->second.host_alive" in binding_header
    assert binding_header.index("if(owner&&rev<=revision)return result;") < binding_header.index("if(owner&&(rev-revision>3")
    assert (root / "ci-runtime/NPC_WORLD_STABILIZATION_0770.md").is_file()
    monster_native = (root / "upstream/src/xrGame/CustomMonster.cpp").read_text(encoding="utf-8")
    assert "cst_instance_=cst_ai_authority::next_instance();" in monster_native
    assert "cst_instance_=0;" in monster_native
    assert (root / "ci-runtime/UNIFIED_NPC_LIFECYCLE_0762.md").is_file()
    assert (root / "ci-runtime/UNIFIED_NPC_STATE_MACHINE_0761.md").is_file()
    assert "presentation_eligible(local,remote,scripted)" in movement_hook
    stalker_native = (root / "upstream/src/xrGame/ai/stalker/ai_stalker.cpp").read_text(encoding="utf-8")
    assert "planner_owned(cst_can_follow(),movement().cst_follow_active(),false)" in stalker_native
    assert "if (cst_idle_lease_active())" in stalker_native
    assert "Host idle lease: suppress only local decision making." in stalker_native
    assert "movement().update(Device.dwTimeGlobal-m_dwLastUpdateTime);" in stalker_native
    assert "if (Remote() || cst_idle_lease_active())" not in stalker_native
    assert "movement().update(update_delta);" in stalker_native
    assert (root / "ci-runtime/UNIFIED_NPC_AUTHORITY_0760.md").is_file()
    assert "clone(*chosen,st_Effect,sg_Undefined)" in audio_native and "play_at_pos(nullptr,position)" in audio_native
    assert "m_cst_audio_events.observe" in audio_native and "set_time(elapsed)" in audio_native
    assert (root / "ci-runtime/NATIVE_NPC_AUDIO_0754.md").is_file()
    assert (root / "ci-runtime/NATIVE_NPC_ACTIVITY_0752.md").is_file()
    assert (root / "ci-runtime/NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md").is_file()
    assert "cst_ai_authority::valid" in animation
    animation_update=(root / "upstream/src/xrGame/stalker_animation_manager_update.cpp").read_text(encoding="utf-8")
    assert "cst_rest_play(native_priority)" in animation_update
    assert "const bool cst_has_rest=m_cst_rest_playing||!m_cst_rest_name.empty();" in animation_update
    assert animation_update.count("native_priority=native_priority||(cst_has_rest&&cst_native_transition_pending());")==2
    assert "if(!m_cst_rest_playing&&m_cst_rest_name.empty())return false;" in animation
    assert "native_release_preserves_pairs(native_owner,native_priority)" in animation
    assert "cst_native_transition_pending())return false;" in (root / "upstream/src/xrGame/CustomMonster.cpp").read_text(encoding="utf-8")
    assert "transition_deferred=%u" in movement_hook
    assert "route_recovered=%u" in movement_hook and "route_identity_matches(" in binding_header
    assert "cst_ai_authority::route_catchup(" in (root/"upstream/src/xrGame/stalker_movement_manager_base.cpp").read_text(encoding="utf-8")
    assert "cst_rest_animation::tracks_required(need_update(),m_cst_rest_playing)" in animation_update
    assert animation_update.index("play_delayed_callbacks();",animation_update.index("void CStalkerAnimationManager::update_impl()")) < animation_update.index("if (cst_rest_play(native_priority))") < animation_update.index("if (play_script())")
    assert "cst_rest_animation::mix_rest(first," in animation
    assert "[CST NPC playback]" in animation and "result=active" in animation
    assert (root / "ci-runtime/NATIVE_NPC_ANIMATION_0750.md").is_file()
    assert (root / "ci-runtime/SHARED_NPC_BEHAVIOR_0749.md").is_file()
    assert "dialogue.update(id,world.host,sample)" in server
    assert "cst_talk_begin(m_pOthersInvOwner->object_id());" in talk_native
    assert "cst_talk_choice(m_pCurrentDialog->GetDialogID().c_str(),phrase_id.c_str());" in talk_native
    assert "cst_talk_line(i_am?1u:2u" in talk_native
    assert "StringTable().translate(s.phrase.c_str())" in talk_capture
    assert "generation==cst_dialogue_box.generation" in talk_bridge
    assert "::cst_talk_display(view.talk)" in scene_hook
    task_native = (root / "upstream/src/xrGame/GametaskManager.cpp").read_text(encoding="utf-8")
    assert task_native.count("++cst_task_change_generation;") == 2
    assert "t->ChangeStateCallback();\n    ++cst_task_change_generation;" in task_native
    assert "quest_scan_gate.dirty(quest_generation)" in scene_hook
    assert "now-quest_last_scan<std::chrono::milliseconds(250)" in scene_hook
    assert "quest_scan_gate.consumed(quest_generation)" in scene_hook
    assert "cst_quest::summarize(v)" in scene_hook
    assert 'if(cmd=="progress"){quest_progress_console();return;}' in scene_hook
    assert "row(quest_notice.c_str());" in scene_hook
    quest_manager = (root / "upstream/src/xrGame/GametaskManager.cpp").read_text(encoding="utf-8")
    quest_bridge = (root / "src/bridge.cpp").read_text(encoding="utf-8")
    assert "cst_story_fresh_read" in quest_bridge and "++story_sample_serial" in quest_bridge
    assert "cst_quest_execution::gate.publish_host(v,map,now)" in scene_hook
    assert "cst_quest_execution::gate.completed(" in quest_manager
    assert "cst_remote_completion=true;" in quest_manager
    assert "Confirmed host objective" in quest_manager
    assert "Gate::root_ready(cst_local_root)" in quest_manager
    assert "obj.m_ReceiveTime==obj.m_TimeToComplete" in quest_manager
    assert "gate.root_permits(" in quest_manager
    assert quest_manager.count("cst_quest_execution::supported_type(static_cast<unsigned>(t->GetTaskType()))") == 3
    assert "t->m_ReceiveTime==t->m_TimeToComplete" in quest_manager
    assert "[CST dialogue choice]" in scene_hook
    assert "choices.scope(world.host)" in server
    assert "cst_quest::task_diagnostics(remote,j)" in scene_hook
    assert "cst_quest::summarize(v,1)" in scene_hook
    quest_gate = (root / "upstream/src/xrGame/cst_quest_execution.hpp").read_text(encoding="utf-8")
    assert "now-it->second<std::chrono::seconds(5)" in quest_gate
    assert "pending_.clear();" in quest_gate
    assert "stalker->animation().cst_rest_revoke();" in movement_hook
    assert "npc->cst_release_idle();" in movement_hook
    assert "cst_quest::differences(h->second.journal,j)" in scene_hook
    assert (root / "ci-runtime/SHARED_QUEST_EXECUTION_0768.md").is_file()
    assert (root / "tests/shared_quest_execution_test.cpp").is_file()
    assert 'if(host.kind!="npc"&&confirmed.stationary.count(match.host_id)' in movement_hook
    assert "if(quest_sample)cst_quest_execution::gate.publish_host(v,map,now)" in scene_hook
    assert "cst_quest_execution::gate.retain_cached(v,map)" in scene_hook
    assert "quest_sample=0;" in scene_hook
    assert (root / "ci-runtime/COOPERATIVE_STABILIZATION_0745.md").is_file()
    assert 'access_verb=="PRELIVE"' in server
    assert "cst_pre_room.join_live(pre.id,name,world.host," in server
    assert "cst_pre_room.live_context(pre.name,world.host," in server
    assert "cst_pre_room.live_context(name,world.host," in server
    assert 'return "ERR live_changed";' in server
    assert 'std::string(live_join?"PRELIVE ":"PREJOIN ")+name' in helper
    assert '(waiting||live_join)&&(!link.exchange("PRESEAL "+ticket,reply)' in helper
    assert "const bool waiting=m==Mode::Join&&!boot.revision&&!live_join;" in helper
    pre_room = (root / "src/cst_pre_session.hpp").read_text(encoding="utf-8")
    assert "if(live_host&&now>=live_deadline)" in pre_room
    assert "live_deadline=now+std::chrono::seconds(60)" in pre_room
    assert "if(live_host)live_deadline=now+ticket_duration;" in pre_room
    assert "if(live_host)live_deadline=now;" in pre_room
    assert 'CMD1(CCC_CST_CameraFollow,"cst_camera_follow");' in console
    assert 'first?"FIRSTCHECKPOINT ":"CHECKPOINT "' in transfer
    assert "first=false;history_only=false" in transfer
    assert "cst_first_save_intent(S);" in console
    assert "if(update_name)cst_first_save_written(save_name,temp);" in storage
    assert "hook.checkpoint_request(2,path)" in first and "first_save.written(name)" in first
    assert 'access_verb=="PREWAIT"' in server and 'access_verb=="PRESEAL"' in server
    assert 'link.exchange("PREWAIT "+ticket,reply)' in helper
    assert 'link.exchange("PRESEAL "+ticket,reply)' in helper
    assert helper.index('link.exchange("PRESEAL "+ticket,reply)') < helper.index('pre_output("COMMIT_OK")')
    assert "world.players.empty()&&cst_pre_room.idle()" in server
    assert "local_service.approve();" in server and "local_service.refuse();" in server
    assert "cst_local_service::IdleShutdown idle_shutdown;" in server
    assert "idle_shutdown.poll(playing,idle)" in server
    assert "GetExitCodeProcess(old,&exit_code)" in helper
    assert 'CstPrepareShutdown();Console->Execute("quit");' in page
    pre_menu = (root / "upstream/src/xrGame/ui/cst_pre_menu.inc").read_text(encoding="utf-8")
    assert 'CstPrepareShutdown();Console->Execute("quit");' in pre_menu
    assert "if(m_cst_shutdown_requested)return;" in page
    assert "void CUIMMShniaga::CstPrepareShutdown()" in panel
    assert "m_cst_shutdown_requested=true;" in panel
    assert "CST menu quiesce complete" in panel
    shutdown_trace = (root / "upstream/src/xrCore/cst_shutdown_trace.hpp").read_text(encoding="utf-8")
    shutdown_debug = (root / "upstream/src/xrCore/xrDebug.cpp").read_text(encoding="utf-8")
    shutdown_app = (root / "upstream/src/xrEngine/x_ray.cpp").read_text(encoding="utf-8")
    assert "FILE_APPEND_DATA" in shutdown_trace and "FlushFileBuffers(file)" in shutdown_trace
    assert "C++ terminate before BugTrap" in shutdown_debug and "BT_CallCppFilter();" in shutdown_debug
    assert 'cst_shutdown::write("CApplication destructor body complete");' in shutdown_app
    font_source = (root / "upstream/src/xrEngine/GameFont.cpp").read_text(encoding="utf-8")
    assert 'cst_shutdown::write("font initialized",cst_font_detail);' in font_source
    assert font_source.index('cst_shutdown::write("font destroy begin"') < font_source.index("GEnv.RenderFactory->DestroyFontRender(pFontRender);") < font_source.index('cst_shutdown::write("font destroy complete"')
    assert "cst_shutdown_trace_test" in (root / "CMakeLists.txt").read_text(encoding="utf-8")
    shutdown_core = (root / "upstream/src/xrCore/xrCore.cpp").read_text(encoding="utf-8")
    task_source = (root / "upstream/src/xrCore/Threading/TaskManager.cpp").read_text(encoding="utf-8")
    persistent = (root / "upstream/src/xrEngine/IGame_Persistent.cpp").read_text(encoding="utf-8")
    ai_base = (root / "upstream/src/xrAICore/AISpaceBase.cpp").read_text(encoding="utf-8")
    assert shutdown_app.index("g_pGamePersistent->CstDisconnectForShutdown();") < shutdown_app.index("    Device.Shutdown();")
    fallback = persistent.split("void IGame_Persistent::CstDisconnectForShutdown()", 1)[1].split("void IGame_Persistent::OnAppEnd()", 1)[0]
    assert "if (!g_pGameLevel)" in fallback
    assert fallback.index("g_pGameLevel->net_Stop();") < fallback.index("DestroyLevel(g_pGameLevel);") < fallback.index("Disconnect();")
    assert "VERIFY(!m_game_graph);" in ai_base
    assert shutdown_core.index("TaskScheduler->Shutdown();") < shutdown_core.index("TaskScheduler = nullptr;") < shutdown_core.index("SDL_LogSetOutputFunction(cst_previous_sdl_log, cst_previous_sdl_log_data);") < shutdown_core.index("FS._destroy();")
    assert "void TaskManager::Shutdown()" in task_source and "shouldStop.exchange(true" in task_source
    assert "thread.join();" in task_source and 'cst_shutdown::write("task workers joined");' in task_source
    assert "exception_origin(exPtrs->ExceptionRecord->ExceptionAddress)" in shutdown_debug
    assert (root / "ci-runtime/ENGINE_LIFECYCLE_0747.md").is_file()
    ast.parse((root / "ci/shutdown_trace_wire_test.py").read_text(encoding="utf-8"))
    assert 'const auto cst_main_cp=cst_menu_language(lst);' in menu
    assert 'st->SetText(cst_main_label.empty()?"Cooperative":cst_main_label.c_str());' in menu
    assert "cst_menu_encode(L\"\\u041a\\u043e\\u043e\\u043f\\u0435\\u0440\\u0430\\u0442\\u0438\\u0432\",cst_main_cp)" in menu
    assert 'btn_cst_coop' in menu
    assert (root / "ci-runtime/STABILIZATION_RELEASE_0780.md").is_file()
    assert "request_epoch==r.epoch" in authority_mail
    assert "STORYREAD2" in server and "host_observation" in quest_gate
    for path in (root / "tests").glob("*.py"):
        ast.parse(path.read_text(encoding="utf-8-sig"), filename=str(path))
print(f"PASS static preflight: {len(overlays)} ordered overlays; Python syntax and required sources")
