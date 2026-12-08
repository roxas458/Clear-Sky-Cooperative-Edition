"""Isolated native Dedicated World experiment. No network bridge or public listener."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

MARKER = re.compile(rb"\[CSCE Dedicated World\] tick=(\d+) game_ms=(\d+) objects=(\d+) registry_actor=([01]) local_entity=([01])")
ROOT_ALIAS = re.compile(rb"(?im)^[ \t]*\$app_data_root\$[ \t]*=.*$")

def profile_bytes(original, relative):
    if not re.fullmatch(r"cst_world_probes/[a-zA-Z0-9_-]+", relative):
        raise ValueError("Invalid probe profile")
    if len(ROOT_ALIAS.findall(original)) != 1:
        raise ValueError("Expected exactly one app_data_root alias")
    value = b"$app_data_root$ = true| false| $fs_root$| " + relative.replace("/", "\\").encode("ascii") + b"\\"
    return ROOT_ALIAS.sub(lambda _: value, original)

def engine_args(engine, fs_name, resume=False):
    if not re.fullmatch(r"cst_probe_[a-zA-Z0-9_-]+\.ltx", fs_name):
        raise ValueError("Invalid isolated filesystem config")
    mode = "cst_probe/single/alife/load" if resume else "all/single/alife/new"
    return [str(engine), "-nosplash", "-dedicated", "-fsltx", fs_name,
            "-cst_world_probe", "-start", "server("+mode+")", "client(localhost)"]

def parse_progress(raw):
    rows = [tuple(map(int, m.groups())) for m in MARKER.finditer(raw)]
    if not rows:
        return {"samples":0,"progress":False,"status":"no_native_ticks"}
    # A recreated simulator starts its own counter. Require two ordered
    # observations with rising native tick and game time in the final run.
    start=0
    for i in range(1,len(rows)):
        if rows[i][0]<=rows[i-1][0] or rows[i][1]<rows[i-1][1]:
            start=i
    tail=rows[start:]
    tick, game_ms, count, actor, local = tail[-1]
    advancing=len(tail)>=2 and tick>tail[0][0] and game_ms>tail[0][1] and all(x[2]>0 for x in tail)
    return {"samples":len(tail),"progress":advancing,
            "status":"native_ticks_observed" if advancing else "insufficient_progress",
            "ticks":tick,"game_ms":game_ms,"objects":count,
            "registry_actor":bool(actor),"local_entity":bool(local),
            "actorless_observed":advancing and all(not x[3] and not x[4] for x in tail)}

def inspect_logs(profile):
    logs=sorted((profile/"logs").glob("*.log"),key=lambda p:p.stat().st_mtime_ns)
    if not logs:
        return {"samples":0,"progress":False,"status":"no_log","fatal":False}
    raw=logs[-1].read_bytes()
    result=parse_progress(raw)
    result["fatal"]=b"FATAL ERROR" in raw
    if result["fatal"]:
        result["status"]="native_failure"
        result["progress"]=False
        result["actorless_observed"]=False
    return result

def run(game, seconds, save):
    game=game.resolve()
    engine=game/"bin"/"xrEngine.exe"
    original=game/"fsgame.ltx"
    if not engine.is_file() or not original.is_file():
        raise ValueError("Select the root of a compatible CST installation")
    if save is not None and (not save.is_file() or save.suffix.lower()!=".sav"):
        raise ValueError("Select an existing .sav file")
    folder=game/"cst_world_probes"
    folder.mkdir(exist_ok=True)
    profile=Path(tempfile.mkdtemp(prefix="probe_",dir=folder))
    relative=profile.relative_to(game).as_posix()
    fs_name="cst_probe_"+profile.name+".ltx"
    config=game/fs_name
    # Exclusive creation; do not overwrite the original fsgame or profiles.
    with config.open("xb") as f:
        f.write(profile_bytes(original.read_bytes(),relative))
    (profile/"savedgames").mkdir()
    (profile/"logs").mkdir()
    if save is not None:
        shutil.copyfile(save,profile/"savedgames"/"cst_probe.sav")
    # Explicitly remove inherited CST network settings, including player name.
    env={k:v for k,v in os.environ.items() if not k.upper().startswith("CST_")}
    args=engine_args(engine,fs_name,save is not None)
    print("Probe profile:",relative,flush=True)
    proc=None
    stopped_by_tool=False
    try:
        proc=subprocess.Popen(args,cwd=game,env=env)
        deadline=time.monotonic()+seconds
        while proc.poll() is None and time.monotonic()<deadline:
            time.sleep(.5)
    finally:
        if proc is not None and proc.poll() is None:
            # This is a disposable profile only. Never kill any unrelated game.
            stopped_by_tool=True
            proc.terminate()
            try:proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=10)
    report=inspect_logs(profile)
    report["process_exit"]=proc.returncode
    report["stopped_by_probe"]=stopped_by_tool
    report["authority"]="unverified_native_experiment"
    report["multiplayer_ready"]=False
    if not stopped_by_tool and proc.returncode:
        report["status"]="native_failure"
        report["progress"]=False
        report["actorless_observed"]=False
    (profile/"report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(report,indent=2))
    print("Report:",profile/"report.json")
    return 0 if report["progress"] else 2

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game",type=Path,default=Path.cwd())
    p.add_argument("--seconds",type=int,default=90,choices=range(10,601),metavar="10..600")
    p.add_argument("--save",type=Path,help="Copy an existing save into the disposable profile")
    args=p.parse_args()
    return run(args.game,args.seconds,args.save)

if __name__=="__main__":
    raise SystemExit(main())
