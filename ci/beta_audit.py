"""Report generated-source evidence; never compile, launch or certify gameplay."""
import ast
import hashlib
import json
import re
import subprocess
from pathlib import Path
from release_package import VERSION

ROOT = Path(__file__).resolve().parent.parent
def require(condition, message):
    if not condition:
        raise RuntimeError(message)
def read(name):
    return (ROOT / name).read_text(encoding="utf-8-sig")
def digest(name):
    return hashlib.sha256((ROOT / name).read_bytes()).hexdigest()

def expected_patched_header(source, target, expected_edits):
    """Replay only the declared literal header edits; never execute overlay code."""
    result = read(source)
    overlay = ast.parse(read("ci/cst660.py"), filename="ci/cst660.py")
    applied = 0
    # Explicitly recognize the two-folder entity overlay, the native include,
    # and the stabilization loops. No overlay code is executed.
    folder_headers = {
        "ci/cst_population.hpp": ("(Path('engine'), root)", "folder / 'cst_population.hpp'"),
        "ci/cst_quest_execution.hpp": ("(Path('src'), root)", "folder / 'cst_quest_execution.hpp'"),
    }
    calls = []
    for node in overlay.body:
        if isinstance(node, ast.Expr) and isinstance(node.value, ast.Call):
            calls.append(node.value)
        elif isinstance(node, ast.For) and source == "ci/cst_entity_replication.hpp":
            for stmt in node.body:
                if isinstance(stmt, ast.Assign) and len(stmt.targets) == 1 and isinstance(stmt.targets[0], ast.Name) and stmt.targets[0].id == "entity":
                    if ast.unparse(stmt.value) == "folder / 'cst_entity_replication.hpp'":
                        require(ast.unparse(node.target) == "folder" and
                                ast.unparse(node.iter) == "(Path('engine'), root)",
                                "Unexpected entity overlay target folders")
                        calls.extend(s.value for s in node.body if isinstance(s, ast.Expr) and isinstance(s.value, ast.Call))
        elif isinstance(node, ast.For) and source in folder_headers:
            folders, destination = folder_headers[source]
            for stmt in node.body:
                if not isinstance(stmt, ast.Expr) or not isinstance(stmt.value, ast.Call):
                    continue
                call = stmt.value
                if (isinstance(call.func, ast.Name) and call.func.id == "edit" and call.args
                        and ast.unparse(call.args[0]) == destination):
                    require(ast.unparse(node.target) == "folder" and ast.unparse(node.iter) == folders,
                            "Unexpected stabilization overlay target folders: " + source)
                    calls.append(call)
    for call in calls:
        if not isinstance(call.func, ast.Name) or call.func.id != "edit" or not call.args:
            continue
        path = call.args[0]
        matches = isinstance(path, ast.Constant) and path.value == target
        if source == "ci/cst_entity_replication.hpp":
            matches = isinstance(path, ast.Name) and path.id == "entity"
        elif source == "ci/cst_entity_engine.inc":
            matches = ast.unparse(path) == "root / 'cst_entity_engine.inc'"
        elif source in folder_headers:
            matches = ast.unparse(path) == folder_headers[source][1]
        if not matches:
            continue
        require(len(call.args) == 3 and not call.keywords, "Unexpected header edit signature: " + target)
        old, new = (ast.literal_eval(arg) for arg in call.args[1:])
        require(isinstance(old, str) and isinstance(new, str) and old and result.count(old) == 1,
                "Unexpected header edit anchor: " + target + ": " + str(old)[:100])
        result = result.replace(old, new)
        applied += 1
    require(applied == expected_edits, "Header edit count changed: " + target)
    return result

def audit():
    workflow = read(".github/workflows/windows-build.yml")
    triggers = workflow.split("\npermissions:", 1)[0]
    require("workflow_dispatch:" in triggers and re.search(r"^  push:\n    branches:\n      - cst/0\.16\.4-lan\n    paths:\n      - ci/BUILD_REQUEST\.txt$", triggers, re.M)
            and not re.search(r"^  (pull_request|schedule|workflow_run):", triggers, re.M),
            "Unexpected build trigger policy")
    overlays = re.findall(r"^\s+python (ci/cst\d+\.py)\s*$", workflow, re.M)
    require(len(overlays) == len(set(overlays)) and overlays[-1] == "ci/cst660.py", "Overlay order or version mismatch")
    sources = set()
    for name in overlays:
        tree = ast.parse(read(name), filename=name)
        for node in ast.walk(tree):
            if isinstance(node, ast.Call) and node.args and isinstance(node.args[0], ast.Constant):
                func = node.func
                method = func.id if isinstance(func, ast.Name) else func.attr if isinstance(func, ast.Attribute) else ""
                value = node.args[0].value
                if method == "copyfile" and isinstance(value, str) and value.startswith("ci/"):
                    require((ROOT / value).is_file(), "Missing overlay input: " + value)
                    sources.add(value)
    server = read("src/server.cpp")
    require("reply=lab_connection.request(line);" in server, "Lab pre-join limiter missing")
    require('std::string(argv[1])!="127.0.0.1"||!slots' in server, "Lab loopback guard missing")
    require("player_limit=4" in read("src/cst_session.hpp"), "Gameplay capacity changed")
    require("max_online=4" in read("src/cst_campaign_catalog.hpp"), "Campaign capacity changed")
    require("beta_join_ok(ip)" in read("src/cst_coop_menu.cpp"), "Missing beta join gate")
    pairs = {
        "ci/world_archive_test.cpp": "tests/world_archive_test.cpp",
        "ci/cst_object_reservation.hpp": "src/cst_object_reservation.hpp",
        "ci/object_reservation_test.cpp": "tests/object_reservation_test.cpp",
        "ci/cst_environment_sync.hpp": "src/cst_environment_sync.hpp",
        "ci/environment_sync_test.cpp": "tests/environment_sync_test.cpp",
        "ci/shared_squads_test.cpp": "tests/shared_squads_test.cpp",
        "ci/cst_combat_journal.hpp": "src/cst_combat_journal.hpp",
        "ci/cst_combat_view.hpp": "src/cst_combat_view.hpp",
        "ci/combat_journal_test.cpp": "tests/combat_journal_test.cpp",
        "ci/cst_ai_authority.hpp": "engine/cst_ai_authority.hpp",
        "ci/ai_authority_test.cpp": "tests/ai_authority_test.cpp",
        "ci/entity_replication_test.cpp": "tests/entity_replication_test.cpp",
        "ci/shared_alife_test.cpp": "tests/shared_alife_test.cpp",
        "ci/cst_npc_binding.hpp": "engine/cst_npc_binding.hpp",
        "ci/npc_binding_test.cpp": "tests/npc_binding_test.cpp",
        "ci/actor_registry_test.cpp": "tests/actor_registry_test.cpp",
        "ci/cst_pre_session.hpp": "src/cst_pre_session.hpp",
        "ci/cst_pre_helper.inc": "src/cst_pre_helper.inc",
        "ci/cst_pre_menu.inc": "upstream/src/xrGame/ui/cst_pre_menu.inc",
        "ci/pre_session_test.cpp": "tests/pre_session_test.cpp",
        "ci/cst_lobby.hpp": "src/cst_lobby.hpp",
        "ci/lobby_test.cpp": "tests/lobby_test.cpp",
        "ci/cst_native_probe.inc": "src/cst_native_probe.inc",
        "ci/cst_native_model.hpp": "src/cst_native_model.hpp",
        "ci/cst_native_page.inc": "upstream/src/xrGame/ui/cst_native_page.inc",
        "ci/cst_native_storage.inc": "upstream/src/xrGame/ui/cst_native_storage.inc",
        "ci/cst_beta_menu.inc": "src/cst_beta_menu.inc",
        "ci/verify_beta_zip.py": "ci-runtime/verify_beta_zip.py",
        "ci/cst_world_authority.hpp": "src/cst_world_authority.hpp",
        "ci/cst_character_profiles.hpp": "src/cst_character_profiles.hpp",
        "ci/cst_replication_lab.hpp": "src/cst_replication_lab.hpp",
        "ci/world_authority_test.cpp": "tests/world_authority_test.cpp",
        "ci/character_profiles_test.cpp": "tests/character_profiles_test.cpp",
        "ci/replication_lab_test.cpp": "tests/replication_lab_test.cpp",
        "ci/cst_campaign_recovery.hpp": "src/cst_campaign_recovery.hpp",
        "ci/cst_character_archive.hpp": "src/cst_character_archive.hpp",
        "ci/cst_native_inventory.hpp": "src/cst_native_inventory.hpp",
        "ci/cst_player_equipment.hpp": "src/cst_player_equipment.hpp",
        "ci/cst_native_player_lifetime.hpp": "engine/cst_native_player_lifetime.hpp",
        "ci/cst_native_remote_object.inc": "upstream/src/xrGame/cst_native_remote_object.inc",
        "ci/cst_quest_progress.hpp": "src/cst_quest_progress.hpp",
        "ci/cst_netopt.hpp": "src/cst_netopt.hpp",
        "ci/native_player_lifetime_test.cpp": "tests/native_player_lifetime_test.cpp",
        "ci/player_equipment_test.cpp": "tests/player_equipment_test.cpp",
        "ci/door_confirmations_test.cpp": "tests/door_confirmations_test.cpp",
        "ci/cst_quest_journal_test.cpp": "tests/cst_quest_journal_test.cpp",
        "ci/netopt_test.cpp": "tests/netopt_test.cpp",
        "ci/cst_player_lifecycle.hpp": "src/cst_player_lifecycle.hpp",
        "ci/cst_reload_guard.hpp": "src/cst_reload_guard.hpp",
        "ci/cst_remote_frame_budget.hpp": "src/cst_remote_frame_budget.hpp",
        "ci/cst_player_animation.hpp": "src/cst_player_animation.hpp",
        "ci/cst_npc_motion.hpp": "upstream/src/xrGame/cst_npc_motion.hpp",
        "ci/cst_finite_replay.hpp": "upstream/src/xrGame/cst_finite_replay.hpp",
        "ci/cst_census_order.hpp": "upstream/src/xrGame/cst_census_order.hpp",
        "ci/multiplayer_stability_test.cpp": "tests/multiplayer_stability_test.cpp",
        "ci/CRASH_SAVE_RELOAD_0781.md": "ci-runtime/CRASH_SAVE_RELOAD_0781.md",
        "ci/ENGINE_PERFORMANCE_0782.md": "ci-runtime/ENGINE_PERFORMANCE_0782.md",
        "ci/NETWORK_INTERPOLATION_0783.md": "ci-runtime/NETWORK_INTERPOLATION_0783.md",
        "ci/PLAYER_ANIMATION_0784.md": "ci-runtime/PLAYER_ANIMATION_0784.md",
        "ci/PLAYER_LIFECYCLE_0785.md": "ci-runtime/PLAYER_LIFECYCLE_0785.md",
        "ci/NPC_MOVEMENT_0786.md": "ci-runtime/NPC_MOVEMENT_0786.md",
        "ci/NPC_ANIMATION_0787.md": "ci-runtime/NPC_ANIMATION_0787.md",
        "ci/ALIFE_PERFORMANCE_0788.md": "ci-runtime/ALIFE_PERFORMANCE_0788.md",
        "ci/MULTIPLAYER_STABILITY_0789.md": "ci-runtime/MULTIPLAYER_STABILITY_0789.md",
        "ci/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md": "ci-runtime/PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md",
    }
    for source, target in pairs.items():
        require(digest(source) == digest(target), "Stale generated file: " + target)
    # These files intentionally differ from their copied templates.
    # Require the exact final text after every declared edit, not mere presence.
    patched = {
        "src/cst_actor_registry.hpp": ("ci/cst_actor_registry.hpp", 7),
        "src/cst_unified_alife.hpp": ("ci/cst_unified_alife.hpp", 1),
        "src/cst_world_archive.hpp": ("ci/cst_world_archive.hpp", 1),
        "engine/cst_entity_replication.hpp": ("ci/cst_entity_replication.hpp", 2),
        "upstream/src/xrGame/cst_entity_replication.hpp": ("ci/cst_entity_replication.hpp", 2),
        "upstream/src/xrGame/cst_entity_engine.inc": ("ci/cst_entity_engine.inc", 9),
        "engine/cst_population.hpp": ("ci/cst_population.hpp", 1),
        "upstream/src/xrGame/cst_population.hpp": ("ci/cst_population.hpp", 1),
        "src/cst_quest_execution.hpp": ("ci/cst_quest_execution.hpp", 1),
        "upstream/src/xrGame/cst_quest_execution.hpp": ("ci/cst_quest_execution.hpp", 1),
    }
    for target, (source, count) in patched.items():
        require(read(target) == expected_patched_header(source, target, count),
                "Unexpected generated header: " + target)
    for name in ("cst_native_inventory.hpp", "cst_player_equipment.hpp",
                 "cst_native_player_lifetime.hpp", "cst_quest_progress.hpp"):
        require(digest("ci/" + name) == digest("upstream/src/xrGame/" + name),
                "Stale native generated header: " + name)
    for marker in ('op=="CAMPAIGNRECOVERY"', 'op=="NATIVEINVCHANGES"',
                   'line=="NETCAPS2"', "world.checkpoint.published_checksum()"):
        require(marker in server, "Missing current protocol integration: " + marker)
    cmake = read("CMakeLists.txt")
    require("add_test(NAME native_menu_ux " in cmake, "Missing native UX CTest")
    require("add_test(NAME world_archive " in cmake and "python ci/world_archive_wire_test.py " in workflow, "Missing world archive regressions")
    require("add_test(NAME shared_objects " in cmake and "python ci/object_reservation_wire_test.py " in workflow, "Missing shared object regressions")
    require("add_test(NAME shared_environment " in cmake, "Missing environment regression")
    require("add_test(NAME shared_squads " in cmake and "python ci/shared_squads_wire_test.py " in workflow, "Missing shared squad regressions")
    require("add_test(NAME shared_combat_journal " in cmake and "python ci/combat_journal_wire_test.py " in workflow, "Missing combat journal regressions")
    require("add_test(NAME ai_authority " in cmake, "Missing AI authority regression")
    require("add_test(NAME entity_replication " in cmake, "Missing entity replication regression")
    require("add_test(NAME shared_alife " in cmake and "python ci/shared_alife_wire_test.py " in workflow, "Missing shared A-Life regressions")
    require("add_test(NAME npc_binding_confirmation " in cmake, "Missing NPC binding regression")
    require("add_test(NAME actor_registry " in cmake and "python ci/actor_lifecycle_wire_test.py " in workflow, "Missing actor lifecycle regressions")
    require("add_test(NAME pre_session " in cmake and "python ci/pre_session_wire_test.py " in workflow, "Missing pre-session regressions")
    require("add_test(NAME cooperative_lobby " in cmake and "python ci/lobby_wire_test.py " in workflow, "Missing lobby regressions")
    for test in ("world_authority", "npc_lifecycle", "campaign_revision", "character_profiles", "replication_lab"):
        require("add_test(NAME " + test + " " in cmake, "Missing CTest registration: " + test)
        require("python ci/" + test + "_wire_test.py " in workflow, "Missing TCP regression: " + test)
    report = {
        "version": VERSION,
        "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "generated_source_audit_passed": True,
        "compiled": False,
        "runtime_tests_passed": False,
        "gameplay_validated": False,
        "beta_certified": False,
        "overlays": len(overlays),
        "literal_copy_inputs_checked": len(sources),
        "verified_generated_copies": {target: digest(target) for target in pairs.values()},
        "verified_patched_headers": {target: digest(target) for target in patched},
        "manual_only": False,
        "build_request_path": "ci/BUILD_REQUEST.txt",
        "ordinary_source_push_builds": False,
        "gameplay_player_cap": 4,
        "replication_lab_peer_cap": 32,
        "pending": ["Windows x64 compilation", "CTest and TCP/DLL regressions",
                    "two-PC native gameplay", "one-hour session", "campaign/save integrity", "license review"],
    }
    dest = ROOT / "source-diagnostics"
    dest.mkdir(exist_ok=True)
    (dest / "beta-audit.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS generated-source beta audit; compilation and gameplay not validated")

if __name__ == "__main__":
    audit()
