"""Pure tests for probe isolation and evidence; does not launch a game."""
from pathlib import Path
import tempfile
from csce_world_probe import engine_args, profile_bytes, parse_progress, inspect_logs

original=b"$app_data_root$ = true| false| $fs_root$| _appdata_\\\r\n$game_data$ = true| true| $fs_root$| gamedata\\\r\n"
out=profile_bytes(original,"cst_world_probes/probe_test")
assert b"cst_world_probes\\probe_test\\" in out
assert b"$game_data$ = true| true| $fs_root$| gamedata\\" in out
assert b"_appdata_" not in out
for bad in ("../escape","cst_world_probes/../x","cst_world_probes/x/y"):
    try:profile_bytes(original,bad)
    except ValueError:pass
    else:raise AssertionError(bad)
for bad in (b"",original+original):
    try:profile_bytes(bad,"cst_world_probes/probe_test")
    except ValueError:pass
    else:raise AssertionError("bad alias accepted")
args=engine_args(Path("bin/xrEngine.exe"),"cst_probe_test.ltx")
assert args[-3:]==["-start","server(all/single/alife/new)","client(localhost)"]
assert "-dedicated" in args and "-cst_world_probe" in args
assert engine_args(Path("engine"),"cst_probe_test.ltx",True)[-2]=="server(cst_probe/single/alife/load)"
def row(t,g,actor=1,local=0,count=42):
    return f"[CSCE Dedicated World] tick={t} game_ms={g} objects={count} registry_actor={actor} local_entity={local}\n".encode()
assert not parse_progress(b"unrelated log")["progress"]
assert not parse_progress(row(1,100))["progress"]
assert not parse_progress(row(1,100)+row(2,100))["progress"]
good=parse_progress(row(1,100)+row(9,150))
assert good["progress"] and not good["actorless_observed"]
assert parse_progress(row(1,100,0)+row(9,150,0))["actorless_observed"]
assert not parse_progress(row(1,100)+row(9,150)+row(1,10))["progress"]
assert not parse_progress(row(1,100)+row(9,150,count=0))["progress"]
with tempfile.TemporaryDirectory() as td:
    p=Path(td)
    assert inspect_logs(p)["status"]=="no_log"
    (p/"logs").mkdir()
    (p/"logs"/"engine.log").write_bytes(row(1,100)+row(9,150)+b"FATAL ERROR")
    result=inspect_logs(p)
    assert result["fatal"] and not result["progress"]
print("PASS: probe FS isolation, safe arguments, monotonic native evidence, failure detection")
