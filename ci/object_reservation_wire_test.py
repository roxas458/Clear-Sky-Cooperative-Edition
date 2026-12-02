"""Provisional reservations only; never grant or remove inventory."""
import pathlib,socket,subprocess,sys
from contextlib import ExitStack
from server_ready import wait_ready
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
p=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
                   stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
try:
    wait_ready(p,port)
    with ExitStack() as stack:
        def peer(name):
            s=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=5))
            f=stack.enter_context(s.makefile("rwb"))
            def cmd(line):
                f.write((line+"\n").encode("ascii"));f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            assert cmd("POS marsh 0 0 0")=="OK POS"
            return cmd
        h=peer("Host");g=peer("Guest");other=peer("Other")
        packet="DYNPUT marsh 1 clear - 0 10 1 1 ground bread bread01 0 1 0 0 0 1 1 0 0"
        assert g("OBJECTINFO")=="ERR object_unavailable"
        assert g(packet)=="ERR host_only"
        assert h(packet)=="OK DYNPUT"
        v=g("OBJECTINFO").split()
        assert v[-2:]==["0","0"],v
        assert h(packet)=="OK DYNPUT"
        v=g("OBJECTINFO").split();rev=v[2];assert v[-2:]==["1","0"],v
        grant=g(f"OBJECTRESERVE {rev} 1").split()
        assert grant[:2]==["OBJECTLEASE","1"],grant
        assert other(f"OBJECTRESERVE {rev} 1")=="ERR object_reserved"
        assert other("OBJECTCANCEL "+grant[2])=="ERR object_lease"
        assert g("OBJECTCANCEL "+grant[2])=="OK OBJECTCANCEL"
        assert g("OBJECTCANCEL "+grant[2])=="ERR object_lease"
        assert other(f"OBJECTRESERVE {rev} 1").startswith("OBJECTLEASE ")
        assert h("HIDE")=="OK HIDE"
        assert g("OBJECTINFO")=="ERR object_unavailable"
finally:
    if p.poll() is None:p.kill()
    p.wait(timeout=5)
print("PASS shared object reservation exclusivity and invalidation")
