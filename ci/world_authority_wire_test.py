"""Manual TCP test of world authority epochs, conflicts, and legacy compatibility."""
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
from server_ready import wait_ready

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0))
    port=reserve.getsockname()[1]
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
        def view():return g("AUTHREAD").split("|")[0].split()
        def payload(t):return f"marsh 1 1 0 0 0 0 1 0 0 1 0 | E marsh {t} 1 clear 0"
        first=view()
        assert first[:2]==["AUTH","1"] and first[5:7]==["marsh","0"]
        assert "| L marsh 2" in g("AUTHREAD")
        key=" ".join(first[2:4])
        assert g("AUTHCOOP "+key+" "+payload(1000))=="ERR host_only"
        assert h("AUTHCOOP "+key+" "+payload(1000)).startswith("COOP ")
        assert h("AUTHCOOP "+key+" "+payload(2000))=="ERR auth_conflict"
        second=view()
        assert second[6]=="1" and second[8]=="1000" and int(second[3])==int(first[3])+1
        assert h("COOPUPDATE "+payload(3000)).startswith("COOP ")
        assert h("AUTHCOOP "+" ".join(second[2:4])+" "+payload(4000))=="ERR auth_conflict"
        assert g("COOPREAD").startswith("COOP ")
        time.sleep(4.2)
        assert view()[6]=="0"
        assert h("HIDE")=="OK HIDE"
        assert h("POS marsh 0 0 0")=="OK POS"
        assert view()[2]!=first[2]
        assert h("AUTHCOOP "+key+" "+payload(5000))=="ERR auth_conflict"
        assert h("POS cordon 0 0 0")=="OK POS"
        assert view()[5]=="cordon"
finally:
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS world authority scope, revision conflict, expiry and legacy telemetry")
