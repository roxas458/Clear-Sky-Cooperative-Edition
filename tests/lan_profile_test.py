"""Verify isolated LAN preparation without starting the real game."""
import pathlib
import shutil
import subprocess
import sys
import tempfile

exe=pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    bin=root/"bin"
    bin.mkdir()
    worker=bin/"csce_launcher.exe"
    shutil.copy2(exe,worker)
    (bin/"xrEngine.exe").touch()
    (bin/"csce_bridge.dll").touch()
    original=b"; original\r\n$app_data_root$ = true| false| C:\\old\\\r\n$logs$ = true| false| $app_data_root$| logs\\\r\n"
    (root/"fsgame.ltx").write_bytes(original)
    def run(*args,ok=True):
        result=subprocess.run([str(worker),*args],capture_output=True,timeout=10)
        assert (result.returncode==0)==ok,(args,result.returncode,result.stdout,result.stderr)
    # Documentation-only IP: preparation performs no network operations.
    ip="192.0.2.10"
    run("host",ip,"--isolated-lan","--prepare","--world","--interactions","--native-npc")
    run("guest",ip,"--isolated-lan","--prepare","--world","--interactions","--native-npc")
    run("host","127.0.0.1","--local","--prepare")
    run("guest","127.0.0.1","--local","--prepare")
    for role in ("lan_host","lan_guest","host","guest"):
        profile=root/"cst_profiles"/role
        assert (profile/"savedgames").is_dir()
        assert (profile/"logs").is_dir()
        alias=(root/("cst_"+role+".ltx")).read_bytes()
        assert ("cst_profiles\\"+role+"\\").encode() in alias
        assert b"$logs$ = true| false| $app_data_root$| logs\\" in alias
    assert (root/"fsgame.ltx").read_bytes()==original
    assert not (root/"cst_profiles"/"normal").exists()
    run("host",ip,"--local","--prepare",ok=False)
    run("host",ip,"--prepare",ok=False)
    run("guest",ip,"--local","--isolated-lan","--prepare",ok=False)
    for flag in ("--host-idle","--npc-health","--npc-life","--npc-busy",
                 "--zone-reconcile","--doors","--inventory","--living"):
        run("guest",ip,"--isolated-lan","--prepare",flag)
        run("guest",ip,"--prepare",flag,ok=False)
    run("guest",ip,"--isolated-lan","--prepare","--world","--interactions",
        "--doors","--inventory","--native-npc","--host-idle","--npc-health",
        "--npc-life","--npc-busy","--zone-reconcile","--party-travel")
    assert (root/"fsgame.ltx").read_bytes()==original
print("PASS: LAN isolated profiles, remote option policy, loopback isolation and original fsgame preservation")
