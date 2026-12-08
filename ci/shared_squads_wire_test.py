"""Read-only squad projection on the existing authenticated host feed."""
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
        h=peer("Host");g=peer("Guest")
        def scan(scope,where,online,members=1,full=1):
            return f"ZONEPUT {scope} 123 456 100 2 {full} 0 0 2 R npc stalker one {where} site team 0 7 1 {online} 1 0 0 R squad group team {where} - - 0 7 1 {online} 1 {members} 0"
        assert g("SQUADINFO")=="ERR squad_unavailable"
        assert g(scan("marsh","marsh",1))=="ERR host_only"
        assert h(scan("marsh","marsh",1))=="OK ZONEPUT"
        v=g("SQUADINFO").split()
        assert v[:2]==["SQUADINFO","1"] and v[7:]==["1","1","1","0","0","1"],v
        e,r=v[2:4]
        assert "A2 team group marsh" in g(f"SQUADPAGE {e} {r} 0 32")
        assert "aligned | A1 npc one marsh" in g(f"SQUADMEMBERS {e} {r} A2 0 32")
        assert g(f"SQUADMEMBERS {e} {r} A2 0 33")=="ERR squad_page"
        assert h(scan("marsh","marsh",1,2))=="OK ZONEPUT"
        assert g(f"SQUADPAGE {e} {r} 0 32")=="ERR squad_revision"
        v=g("SQUADINFO").split()
        assert v[9:]==["0","1","0","1"],v
        assert h("HIDE")=="OK HIDE"
        assert g("SQUADINFO")=="ERR squad_unavailable"
        assert h("POS cordon 0 0 0")=="OK POS"
        assert h(scan("cordon","cordon",0))=="OK ZONEPUT"
        v=g("SQUADINFO").split()
        assert v[2]==e and v[5]=="cordon",v
        assert "A1 npc one cordon" in g(f"SQUADMEMBERS {v[2]} {v[3]} A2 0 32")
finally:
    if p.poll() is None:p.kill()
    p.wait(timeout=5)
print("PASS shared squad read views and revision/authority checks")
