"""Manual CI: server observation lifecycle using synthetic valid snapshots."""
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from release_package import VERSION
from server_ready import wait_ready
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
    stdout=subprocess.PIPE,text=True)
try:
    wait_ready(proc, port)
    with ExitStack() as stack:
        def peer(name):
            s=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
            f=stack.enter_context(s.makefile("rwb"))
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return cmd
        h=peer("Host");g=peer("Guest")
        assert h("POS marsh 0 0 0")=="OK POS"
        assert g("POS marsh 0 0 0")=="OK POS"
        a="R mutant flesh flesh_1 cordon - - 0 7 1 0 1 0 1"
        b="R squad group squad_1 cordon - - 0 8 1 0 1 1 0"
        scan="ZONEPUT marsh 123 456 100 2 1 1 1 A cordon 1 1 0 0 1 2 "+a+" "+b
        partial="ZONEPUT marsh 123 456 100 2 0 0 0 1 "+a
        one="ZONEPUT marsh 123 456 100 1 1 1 1 A cordon 1 1 0 0 0 1 "+a
        assert g(scan)=="ERR host_only"
        assert h(scan)=="OK ZONEPUT"
        def info(feed):return g("UAINFO "+feed).split()
        def page(feed):
            v=info(feed);return g(f"UAPAGE {feed} {v[3]} {v[4]} 0 128")
        def events(feed):
            v=info(feed);return g(f"UAEVENTS {feed} {v[3]} 0")
        assert info("A")[7:]==["1","2","2","0","0"]
        assert "A1 mutant" in page("A") and "A2 squad" in page("A")
        assert h(scan.replace("0 7 1","0 100 1"))=="ERR invalid_zone"
        before=info("A")
        assert g("UAPAGE A 0 0 0 1")=="ERR ua_revision"
        assert h(partial)=="OK ZONEPUT"
        assert info("A")[7:]==["0","1","2","0","0"]
        assert "not_observed" not in events("A")
        assert h(one)=="OK ZONEPUT"
        assert "not_observed" not in events("A")
        assert h(one)=="OK ZONEPUT"
        assert "not_observed A2" in events("A")
        assert h(scan)=="OK ZONEPUT"
        assert "A3 squad" in page("A")
        dyn="DYNPUT marsh 1 clear - 0 10 1 1 door physic_object door1 0 1 0 0 0 0 0.2 1 0"
        assert g(dyn)=="ERR host_only"
        assert h(dyn)=="OK DYNPUT"
        assert "D1 door" in page("D")
        assert g("UAPAGE D "+info("D")[3]+" "+info("D")[4]+" 0 129")=="ERR ua_page"
        assert h("HIDE")=="OK HIDE"
        assert g("UAPAGE A 0 0 0 1")=="ERR ua_unavailable"
        assert g("UAPAGE D 0 0 0 1")=="ERR ua_unavailable"
        assert h("POS marsh 0 0 0")=="OK POS"
        assert h(scan)=="OK ZONEPUT"
        assert info("A")[3]!=before[3]
        time.sleep(5.2)
        assert info("A")[5]=="0"
finally:
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS unified catalogue host authority, validation, stable pages, disappearance, HIDE and expiry")
