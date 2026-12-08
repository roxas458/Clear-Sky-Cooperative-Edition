"""Shared A-Life on the existing host-only whole-graph census transport."""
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
            return cmd
        h=peer("Host");g=peer("Guest")
        assert h("POS marsh 0 0 0")=="OK POS"
        assert g("POS marsh 0 0 0")=="OK POS"
        def scan(scope,where,online):
            return f"ZONEPUT {scope} 123 456 100 2 1 0 0 2 R npc stalker one {where} site team 0 7 1 {online} 1 0 0 R squad group team {where} - - 0 7 1 {online} 1 1 0"
        assert g(scan("marsh","marsh",1))=="ERR host_only"
        assert h(scan("marsh","marsh",1))=="OK ZONEPUT"
        first=g("ALIFESHARED").split()
        assert first[:2]==["ALIFESHARED","1"] and first[7:13]==["1","0","0","1","0","2"],first
        old=g(f"ALIFEPAGE {first[2]} {first[3]} 0 64")
        assert "A1 npc" in old and "site team A2 1 0" in old,old
        assert h("HIDE")=="OK HIDE"
        assert g("ALIFESHARED")=="ERR alife_unavailable"
        assert h("POS cordon 0 0 0")=="OK POS"
        assert h(scan("cordon","cordon",0))=="OK ZONEPUT"
        current=g("ALIFESHARED").split()
        assert current[2]==first[2] and current[3]!=first[3] and current[5]=="cordon",current
        assert current[7:13]==["0","1","0","1","0","2"],current
        assert "A1 npc" in g(f"ALIFEPAGE {current[2]} {current[3]} 0 64")
        assert g(f"ALIFEPAGE {first[2]} {first[3]} 0 64")=="ERR alife_revision"
        assert g(f"ALIFEPAGE {current[2]} {current[3]} 0 65")=="ERR alife_page"
finally:
    if p.poll() is None:p.kill()
    p.wait(timeout=5)
print("PASS shared A-Life map continuity and squad observations")
