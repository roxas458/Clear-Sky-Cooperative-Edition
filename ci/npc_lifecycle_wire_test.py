"""Manual TCP checks of NPC lifecycle on the existing host-only ZONEPUT stream."""
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from server_ready import wait_ready

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
                      stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
try:
    wait_ready(proc,port)
    with ExitStack() as stack:
        def peer(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
            stream=stack.enter_context(sock.makefile("rwb"))
            def cmd(line):
                stream.write((line+"\n").encode("ascii"));stream.flush()
                return stream.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return cmd
        h=peer("Host");g=peer("Guest")
        assert h("POS marsh 0 0 0")=="OK POS"
        assert g("POS marsh 0 0 0")=="OK POS"
        def row(level="marsh",graph=7,online=1,alive=1):
            return f"R npc stalker one {level} - - 0 {graph} 1 {online} {alive} 0 0"
        def scan(rows,complete=True,total=None):
            n=len(rows)
            return f"ZONEPUT marsh 123 456 100 {n if total is None else total} {int(complete)} 0 0 {n}"+(" "+" ".join(rows) if n else "")
        def info():return g("NPCINFO").split()
        def page():
            x=info();return g(f"NPCPAGE {x[2]} {x[3]} 0 64")
        def events():
            x=info();return g(f"NPCEVENTS {x[2]} 0 64")
        assert g(scan([row()]))=="ERR host_only"
        assert h(scan([row()]))=="OK ZONEPUT"
        first=info()
        assert first[:2]==["NPCINFO","1"] and first[7:9]==["1","1"]
        assert "A1 npc" in page() and "baseline A1" in events()
        assert h(scan([row("cordon",8,0)]))=="OK ZONEPUT"
        assert "offline A1" in events() and "map_changed A1" in events()
        assert g(f"NPCPAGE {first[2]} {first[3]} 0 1")=="ERR npc_revision"
        dead=row("cordon",8,0,0)
        assert h(scan([dead]))=="OK ZONEPUT"
        assert "death_observed A1" in events()
        assert h(scan([],False,1))=="OK ZONEPUT"
        assert "missing A1" in events() and "not_observed" not in events()
        assert "A1 npc" in page()
        assert h(scan([dead]))=="OK ZONEPUT"
        assert "reobserved A1" in events()
        assert h(scan([]))=="OK ZONEPUT"
        assert h(scan([]))=="OK ZONEPUT"
        assert "not_observed A1" in events() and "A1 npc" not in page()
        assert h(scan([row()]))=="OK ZONEPUT"
        assert "A2 npc" in page()
        assert h(scan([row(),row()]))=="OK ZONEPUT"
        assert "ambiguous A2" in events() and "A2 npc" not in page()
        assert h(scan([row()]))=="OK ZONEPUT"
        assert "A3 npc" in page()
        assert g("UAINFO A").startswith("UAINFO 1 A ")
        assert h("HIDE")=="OK HIDE"
        assert g("NPCPAGE 0 0 0 1")=="ERR npc_unavailable"
        assert h("POS marsh 0 0 0")=="OK POS"
        assert h(scan([row()]))=="OK ZONEPUT"
        assert info()[2]!=first[2]
        time.sleep(5.2)
        assert info()[4]=="0"
finally:
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS NPC lifecycle, identity quarantine, observation loss, epochs and expiry")
