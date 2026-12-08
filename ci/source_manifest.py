"""Create a source-only audit report. Never compiles or starts the game."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
from release_package import VERSION

root=Path(__file__).resolve().parent.parent
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
workflow=(root/".github/workflows/windows-build.yml").read_text(encoding="utf-8")
overlays=re.findall(r"^\s+python (ci/cst\d+\.py)\s*$",workflow,re.M)
required=["src/server.cpp","src/bridge.cpp","src/bridge.h","src/remote_players.hpp","src/cst_coop_menu.cpp",
          "src/cst_server_browser.hpp","src/cst_admin.hpp","src/cst_actor_registry.hpp",
          "src/cst_unified_alife.hpp","tests/shared_alife_test.cpp","tests/shared_squads_test.cpp","src/cst_environment_sync.hpp","upstream/src/xrGame/cst_environment_sync.hpp","tests/environment_sync_test.cpp","src/cst_object_reservation.hpp","tests/object_reservation_test.cpp","src/cst_world_archive.hpp","tests/world_archive_test.cpp","ci/world_archive_wire_test.py","ci/object_reservation_wire_test.py","ci/shared_squads_wire_test.py","ci/shared_alife_wire_test.py","tests/npc_lifecycle_test.cpp","src/cst_world_authority.hpp","src/cst_campaign_progress.hpp","src/cst_campaign_revision.hpp","src/cst_character_profiles.hpp","src/cst_replication_lab.hpp","ci/beta_audit.py","src/cst_beta_menu.inc","src/cst_native_model.hpp","src/cst_native_probe.inc","src/cst_pre_session.hpp","src/cst_pre_helper.inc","upstream/src/xrGame/ui/cst_pre_menu.inc","tests/pre_session_test.cpp","engine/cst_npc_binding.hpp","upstream/src/xrGame/cst_npc_binding.hpp","tests/npc_binding_test.cpp","engine/cst_entity_replication.hpp","upstream/src/xrGame/cst_entity_replication.hpp","upstream/src/xrGame/cst_entity_engine.inc","tests/entity_replication_test.cpp","engine/cst_ai_authority.hpp","upstream/src/xrGame/cst_ai_authority.hpp","tests/ai_authority_test.cpp","src/cst_combat_journal.hpp","src/cst_combat_view.hpp","upstream/src/xrGame/cst_combat_view.hpp","tests/combat_journal_test.cpp","ci/combat_journal_wire_test.py","ci/actor_lifecycle_wire_test.py","src/cst_lobby.hpp","upstream/src/xrGame/cst_lobby.hpp","tests/lobby_test.cpp","ci/cst_lobby_api.inc","tests/cst_native_model_test.cpp","upstream/src/xrGame/ui/cst_native_page.inc","upstream/src/xrGame/ui/cst_native_storage.inc","ci/verify_beta_zip.py","tests/replication_lab_test.cpp","tests/character_profiles_test.cpp","tests/campaign_revision_test.cpp","src/cst_shared_saves.hpp",
          "upstream/src/xrGame/cst_engine_hook.hpp","upstream/src/xrGame/Actor_Network.cpp",
          "upstream/src/xrGame/ui/UIMMShniaga.cpp","CMakeLists.txt"]
required.extend([
    "src/cst_campaign_recovery.hpp", "src/cst_character_archive.hpp",
    "src/cst_native_inventory.hpp", "src/cst_player_equipment.hpp",
    "src/cst_quest_execution.hpp", "src/cst_quest_progress.hpp", "src/cst_netopt.hpp",
    "src/cst_persistent_world.hpp", "src/cst_story.hpp", "src/cst_zone_census.hpp",
    "engine/cst_native_player_lifetime.hpp", "engine/cst_population.hpp",
    "upstream/src/xrGame/cst_native_player_lifetime.hpp",
    "upstream/src/xrGame/cst_native_remote_object.inc",
    "upstream/src/xrGame/cst_native_inventory.hpp",
    "upstream/src/xrGame/cst_player_equipment.hpp",
    "upstream/src/xrGame/cst_population.hpp",
    "upstream/src/xrGame/cst_quest_execution.hpp",
    "upstream/src/xrGame/cst_quest_progress.hpp",
    "tests/native_player_lifetime_test.cpp", "tests/player_equipment_test.cpp",
    "tests/door_confirmations_test.cpp", "tests/cst_quest_journal_test.cpp",
    "tests/actor_registry_test.cpp", "tests/netopt_test.cpp",
    "upstream/src/xrGame/cst_npc_follow.inc",
    "upstream/src/xrGame/cst_stalker_rest_animation.inc",
    "upstream/src/xrGame/cst_npc_rest_animation.hpp",
    "tests/native_route_test.cpp", "ci-runtime/NPC_WORLD_STABILIZATION_0770.md",
    "src/cst_remote_frame_budget.hpp", "upstream/src/xrGame/cst_remote_frame_budget.hpp",
    "tests/remote_frame_budget_test.cpp", "ci-runtime/ENGINE_PERFORMANCE_0782.md",
    "tests/network_interpolation_test.cpp",
    "ci-runtime/NETWORK_INTERPOLATION_0783.md",
    "src/cst_player_animation.hpp", "upstream/src/xrGame/cst_player_animation.hpp",
    "tests/player_animation_test.cpp", "ci-runtime/PLAYER_ANIMATION_0784.md",
    "src/cst_player_lifecycle.hpp", "tests/player_lifecycle_test.cpp", "ci-runtime/PLAYER_LIFECYCLE_0785.md",
    "tests/cst_player_lifecycle.hpp", "tests/multiplayer_stability_test.cpp", "ci-runtime/MULTIPLAYER_STABILITY_0789.md",
    "upstream/src/xrGame/cst_npc_motion.hpp", "tests/cst_npc_motion.hpp", "tests/npc_motion_test.cpp", "ci-runtime/NPC_MOVEMENT_0786.md",
    "src/cst_finite_replay.hpp", "engine/cst_finite_replay.hpp", "upstream/src/xrGame/cst_finite_replay.hpp",
    "tests/cst_finite_replay.hpp", "tests/npc_animation_test.cpp", "ci-runtime/NPC_ANIMATION_0787.md",
    "upstream/src/xrGame/cst_census_order.hpp", "tests/cst_census_order.hpp", "tests/census_order_test.cpp", "ci-runtime/ALIFE_PERFORMANCE_0788.md",
    "ci-runtime/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md", "ci-runtime/CST_0.79.0_README.txt", "ci-runtime/CST_README.txt",
    "tests/cst_hud_world.hpp", "tests/native_actor_reload_test.cpp", "ci-runtime/NATIVE_ACTOR_RELOAD_0791.md",
    "upstream/src/xrGame/cst_animation_recovery.hpp", "tests/cst_animation_recovery.hpp",
    "tests/guest_animation_recovery_test.cpp", "ci-runtime/GUEST_ANIMATION_RECOVERY_0792.md",
    "ci-runtime/NPC_ANIMATION_SYNC_0793.md",
    "src/cst_npc_bulk.hpp", "tests/cst_npc_bulk.hpp", "tests/npc_bulk_test.cpp", "ci-runtime/NPC_NETWORK_UPDATE_0794.md",
    "tests/cst_ai_authority.hpp", "tests/npc_position_test.cpp", "ci-runtime/NPC_POSITION_RECONCILIATION_0795.md",
    "src/cst_native_transfer.hpp", "upstream/src/xrGame/cst_peer_contacts.hpp",
    "src/cst_give_delivery.hpp","src/cst_give_save.hpp","upstream/src/xrGame/cst_give_item.hpp",
    "upstream/src/xrGame/cst_give_native.inc","upstream/src/xrGame/cst_give_spawn.inc",
    "upstream/src/xrGame/GameObject.cpp",
    "src/cst_give_client.hpp", "upstream/src/xrGame/cst_give_client.hpp",
    "upstream/src/xrGame/ui/cst_give_ui.inc", "upstream/src/xrGame/ui/UIActorMenuInventory.cpp",
    "upstream/src/xrGame/ui/UIActorMenu.cpp", "upstream/src/xrGame/ui/UIActorMenu_action.cpp",
    "upstream/src/xrGame/Level_Bullet_Manager.cpp", "upstream/src/xrGame/Level_Bullet_Manager.h",
])
if len(required) != len(set(required)):
    raise RuntimeError("Duplicate generated-source manifest entry")
for name in required:
    p=root/name
    if not p.is_file() or not p.stat().st_size:raise RuntimeError("Missing generated source: "+name)
bridge=(root/"src/bridge.cpp").read_text(encoding="utf-8")
for line in bridge.splitlines():
    if "command.rfind" in line and "POSEPROFILE" in line:
        if line.count('command.rfind("POSEACTOR ",0)==0')!=1:
            raise RuntimeError("POSEACTOR classification missing or duplicated")
        break
else:raise RuntimeError("Missing pose classification")
report={"version":VERSION,"compiled":False,"gameplay_validated":False,
        "source_commit":subprocess.check_output(["git","rev-parse","HEAD"],cwd=root,text=True).strip(),
        "openxray_commit":subprocess.check_output(["git","rev-parse","HEAD"],cwd=root/"upstream",text=True).strip(),
        "overlays":[{"path":name,"sha256":digest(root/name)} for name in overlays],
        "generated_files":{name:digest(root/name) for name in required}}
out=root/"source-diagnostics";out.mkdir(exist_ok=True)
(out/"source-manifest.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
print("PASS generated-source manifest; no binary build performed")
