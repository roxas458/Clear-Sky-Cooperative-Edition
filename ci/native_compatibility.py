"""CSCE native build validation. Preserve the pre-rebranding C ABI."""
import argparse
import ctypes
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_EXPORTS = frozenset(
    ["cst_campaign_mode","cst_campaign_read","cst_campaign_result","cst_checkpoint_fetch_revision","cst_checkpoint_history","cst_checkpoint_request","cst_checkpoint_status","cst_clear_pose","cst_combat_recent","cst_cutscene_read","cst_cutscene_submit","cst_dialogue_choice_read","cst_dialogue_choice_submit","cst_dialogue_read","cst_dialogue_submit","cst_dynamic_enable","cst_dynamic_read","cst_dynamic_submit","cst_give_read","cst_give_submit","cst_give_work","cst_interact_enable","cst_interact_read","cst_interact_submit","cst_inventory_reply","cst_inventory_request","cst_inventory_scan","cst_lobby_action","cst_lobby_read","cst_lobby_result","cst_net_stats","cst_party_read","cst_pose","cst_pose_actor","cst_pose_appearance","cst_pose_profile","cst_pose_replica","cst_remote_appearance","cst_remote_players","cst_remote_poses","cst_remote_presence","cst_remote_replicas","cst_start","cst_status","cst_stop","cst_story_fresh_read","cst_story_mark","cst_story_read","cst_story_status","cst_story_submit","cst_sync_read","cst_sync_submit","cst_teamplay_read","cst_teamplay_result","cst_teamplay_signal","cst_tick","cst_travel_begin","cst_travel_cancel","cst_travel_status","cst_ui_fetch","cst_ui_ready","cst_ui_roster","cst_world_enable","cst_world_read","cst_world_role","cst_world_status","cst_world_submit","cst_zone_enable","cst_zone_read","cst_zone_submit"] 
)
def check(condition, message):
    if not condition:
        raise RuntimeError(message)

def read(path):
    return (ROOT / path).read_text(encoding="utf-8-sig")

def validate_source():
    header = read("src/bridge.h")
    declarations = re.findall(r"\bCST_API\s+[\w\s*]+?\s+(cst_\w+)\s*\(", header)
    check(len(declarations) == len(EXPECTED_EXPORTS) and
          set(declarations) == EXPECTED_EXPORTS, "Legacy DLL declarations changed")
    hook = read("engine/openxray/src/xrGame/csce_engine_hook.hpp")
    lookups = set(re.findall(r'GetProcAddress\([^,]+,\s*"(cst_\w+)"\)', hook))
    check(lookups and lookups <= EXPECTED_EXPORTS,
          "Unknown legacy bridge lookup: " + str(sorted(lookups - EXPECTED_EXPORTS)))
    check('L"csce_bridge.dll"' in hook, "Engine must load the renamed bridge")
    check("clear sky together" not in hook.lower() and "cst_launcher.exe" not in hook.lower(),
          "Obsolete title or retired launcher in the native UI")
    workflow = read(".github/workflows/native-windows-build.yml")
    scripts = set(re.findall(r"\b(?:ci|tests)/[\w.-]+\.py\b", workflow))
    for path in scripts:
        check((ROOT / path).is_file(), "Missing CI script: " + path)
    check(not re.search(r"\b(?:build/(?:Debug|Release)|out/bin)/cst_[\w.]+", workflow),
          "Legacy binary name in CI")
    manifest = json.loads(read("docs/migration/native-source-manifest.json"))
    mapping = json.loads(read("docs/migration/csce-path-map.json"))
    retired = {"ci/beta_audit.py", "ci/cst_lobby_api.inc"}
    def source_path(name):
        name = mapping.get(name, name)
        if name.startswith("upstream/"):
            name = "engine/openxray/" + name[len("upstream/"):]
        return ROOT / name
    for name in manifest["required_files"]:
        if name not in retired:
            check(source_path(name).is_file(), "Missing native source: " + name)
    for name in manifest["engine_files"]:
        check(source_path("upstream/" + name).is_file(),
              "Missing engine override: " + name)
    import release_package
    for name in release_package.REQUIRED:
        if not name.startswith(("bin/", "gamedata/")) and name != "OPENXRAY_COMMIT.txt":
            check((ROOT / "ci-runtime" / name).is_file(), "Missing runtime asset: " + name)
    check(read("ci/verify_beta_zip.py") == read("ci-runtime/verify_beta_zip.py"),
          "Packaged verifier differs from build verifier")
    check(f"$manifest.version -ne '{release_package.VERSION}'" in read("ci-runtime/VERIFY_CSCE.ps1"),
          "PowerShell verifier disagrees with the distribution version")
    check(release_package.NAME == f"CSCE-{release_package.VERSION}-Windows-x64.zip",
          "Package naming mismatch")
    print(f"PASS source compatibility: {len(EXPECTED_EXPORTS)} legacy exports, "
          f"{len(manifest['engine_files'])} engine overrides, {len(scripts)} CI scripts")

def validate_library(path):
    path = path.resolve(strict=True)
    check(path.name.lower() == "csce_bridge.dll", "Expected renamed Windows DLL")
    library = ctypes.CDLL(str(path))
    missing = [name for name in sorted(EXPECTED_EXPORTS)
               if not hasattr(library, name)]
    check(not missing, "Missing DLL exports: " + ", ".join(missing))
    # Only resolve symbols, do not invoke network/game functions.
    print(f"PASS {path.name}: all {len(EXPECTED_EXPORTS)} legacy exports resolve")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dll", type=Path)
    args = parser.parse_args()
    if args.dll is None:
        validate_source()
    else:
        validate_library(args.dll)
