"""Offline integrity check of a CST 0.79.0 candidate ZIP; never extracts or executes."""
import argparse
import hashlib
import json
import re
import stat
import zipfile
from pathlib import Path, PurePosixPath

VERSION = "0.79.0"
REQUIRED = {"gamedata/textures/cst/menu_fill.dds", "VERIFY_CSCE.ps1", "csce_playtest.py", "PLAYTEST_RU.md",
            "bin/xrEngine.exe", "bin/xrGame.dll", "bin/csce_bridge.dll",
            "bin/csce_server.exe", "bin/csce_client.exe", "bin/csce_launcher.exe",
            "bin/csce_coop_menu.exe", "COOPERATIVE_BETA_050.md", "NATIVE_MENU_UX_051.md", "NATIVE_SERVER_BROWSER_052.md", "COOPERATIVE_LOBBY_053.md", "NEXT_GENERATION_060.md", "SESSION_STABILIZATION_061.md", "SEAMLESS_SESSION_0610.md", "NATIVE_ACTOR_LIFECYCLE_062.md", "NATIVE_NPC_INTEGRATION_063.md", "SHARED_ALIFE_064.md", "WORLD_CONVERGENCE_0641.md", "NATIVE_ENTITY_REPLICATION_0642.md", "AI_AUTHORITY_0643.md", "SHARED_COMBAT_0644.md", "SHARED_SQUADS_0645.md", "SHARED_ENVIRONMENT_0646.md", "SHARED_OBJECTS_0647.md", "WORLD_PERSISTENCE_0648.md", "verify_beta_zip.py",
            "CSCE_0.79.0_README.txt", "COOPERATIVE_STABILIZATION_0745.md", "ENGINE_LIFECYCLE_0747.md", "NATIVE_SEAMLESS_TRANSITION_0748.md", "SHARED_NPC_BEHAVIOR_0749.md", "NATIVE_NPC_ANIMATION_0750.md", "NATIVE_NPC_ANIMATION_TRANSITIONS_0751.md", "NATIVE_NPC_ACTIVITY_0752.md", "NATIVE_NPC_ATTACHMENTS_0753.md", "NATIVE_NPC_AUDIO_0754.md", "UNIFIED_NPC_AUTHORITY_0760.md", "UNIFIED_NPC_STATE_MACHINE_0761.md", "UNIFIED_NPC_LIFECYCLE_0762.md", "NATIVE_CLEAR_SKY_MENU_0763.md", "NATIVE_MULTIPLAYER_LOBBY_0764.md", "NATIVE_MENU_REPAIR_0765.md", "NPC_BEHAVIOR_STABILIZATION_0766.md", "NATIVE_PLAYER_EQUIPMENT_FIX_0767.md", "SHARED_QUEST_EXECUTION_0768.md", "NPC_WORLD_STABILIZATION_0770.md", "STABILIZATION_RELEASE_0780.md", "CRASH_SAVE_RELOAD_0781.md", "ENGINE_PERFORMANCE_0782.md", "NETWORK_INTERPOLATION_0783.md", "PLAYER_ANIMATION_0784.md", "PLAYER_LIFECYCLE_0785.md", "NPC_MOVEMENT_0786.md", "NPC_ANIMATION_0787.md", "ALIFE_PERFORMANCE_0788.md", "MULTIPLAYER_STABILITY_0789.md", "PERFORMANCE_GAMEPLAY_STABILIZATION_0790.md", "OPENXRAY_COMMIT.txt"}
PRIVATE = {"cst_profiles","cst_persistent","cst_campaigns","cst_world_probes","cst_access.local",
           "appdata","_appdata_","savedgames","logs","screenshots"}
SUFFIXES = {".sav",".save",".cst",".log",".dmp",".tmp",".pdb"}
def require(ok, message):
    if not ok:
        raise ValueError(message)
def safe_name(name):
    p = PurePosixPath(name)
    return (bool(p.parts) and not p.is_absolute() and p.as_posix()==name and
            not any(c in name for c in ("\\",":","\x00")) and
            all(x not in (".","..") and x.rstrip(" .")==x and x.casefold() not in PRIVATE for x in p.parts)
            and name.casefold() not in {"csce_launcher.exe","csce_gui.exe","bin/csce_gui.exe","cst_launcher.exe","cst_gui.exe","bin/cst_gui.exe","bin/cst_launcher.exe","bin/cst_server.exe","bin/cst_client.exe","bin/cst_bridge.dll","bin/cst_coop_menu.exe"}
            and p.parts[0].casefold() not in {"patches","fsgame.ltx"} and p.suffix.casefold() not in SUFFIXES)
def verify(path, expected=None):
    if expected is not None:
        require(re.fullmatch(r"[a-fA-F0-9]{64}",expected), "Invalid expected SHA-256")
        with path.open("rb") as f:
            require(hashlib.file_digest(f,"sha256").hexdigest()==expected.lower(),"Archive SHA-256 mismatch")
    with zipfile.ZipFile(path) as z:
        entries=z.infolist()
        require(0<len(entries)<=4096,"Unexpected archive entry count")
        names=[i.filename for i in entries]
        require(len(set(n.casefold() for n in names))==len(names),"Duplicate archive names")
        require(all(safe_name(n) for n in names),"Unsafe archive path")
        require(all(not i.is_dir() and not stat.S_ISLNK(i.external_attr>>16) for i in entries),"Non-file archive entry")
        require(sum(i.file_size for i in entries)<=2*1024**3,"Archive exceeds verification size limit")
        require("CSCE_MANIFEST.json" in names and z.getinfo("CSCE_MANIFEST.json").file_size<=2*1024**2,"Missing or oversized manifest")
        m=json.loads(z.read("CSCE_MANIFEST.json"))
        require(isinstance(m,dict),"Invalid manifest object")
        require(m.get("version")==VERSION and m.get("channel")=="experimental" and
                m.get("milestone")=="cooperative_beta_candidate" and m.get("gameplay_validated") is False,
                "Unexpected release identity")
        for key in ("source_commit","openxray_commit"):
            require(isinstance(m.get(key),str) and re.fullmatch(r"[a-f0-9]{40}",m[key]),"Invalid commit identity")
        files=m.get("files")
        require(isinstance(files,dict) and set(files)==set(names)-{"CSCE_MANIFEST.json"} and REQUIRED<=set(files),
                "Manifest file list mismatch")
        for name,row in files.items():
            require(isinstance(row,dict) and type(row.get("size")) is int and row["size"]==z.getinfo(name).file_size
                    and row["size"]>0 and isinstance(row.get("sha256"),str) and re.fullmatch(r"[a-f0-9]{64}",row["sha256"]),
                    "Invalid manifest entry: "+name)
            with z.open(name) as f:
                require(hashlib.file_digest(f,"sha256").hexdigest()==row["sha256"],"File hash mismatch: "+name)
        require(z.read("OPENXRAY_COMMIT.txt").decode("utf-8-sig").strip()==m["openxray_commit"],"OpenXRay commit mismatch")
        return {"version":VERSION,"files":len(files),"source_commit":m["source_commit"],
                "openxray_commit":m["openxray_commit"],"external_hash_checked":expected is not None,
                "gameplay_validated":False}
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("--sha256",help="Expected digest from a trusted source")
    a=p.parse_args()
    print(json.dumps(verify(a.archive,a.sha256),indent=2))
if __name__=="__main__":
    main()
