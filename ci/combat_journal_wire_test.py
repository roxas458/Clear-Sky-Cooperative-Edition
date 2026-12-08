"""Host-only snapshot-derived state journal; no client-issued damage requests."""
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
        def pack(hp,alive=1):
            row=rf"WENTITY 10 mutant marsh team_1 1 2 3 {alive} D 0 dog dog0007 monsters\dog\dog.ogf 0 {hp} X 0 0 0 0"
            return "WPACK WBEGIN|WMETA 123 clear|"+row+"|WCOMMIT"
        assert g("COMBATINFO")=="ERR combat_unavailable"
        assert g("COMBATRECENT")=="ERR combat_unavailable"
        assert h(pack(.75))=="OK WPACK"
        first=g("COMBATINFO").split()
        assert first[:2]==["COMBATINFO","1"] and first[-1]=="0",first
        assert g(pack(.5))=="ERR host_only"
        assert h(pack(5))=="ERR invalid_pack"
        assert g("COMBATINFO").split()==first
        assert h(pack(.5))=="OK WPACK"
        second=g("COMBATINFO").split()
        assert second[-1]=="1"
        recent=g("COMBATRECENT")
        assert recent.startswith("COMBATRECENT 1 ") and "health_changed" in recent
        assert g("COMBATRECENT extra")=="ERR combat_arguments"
        assert "health_changed 10 mutant dog dog0007 750 500 1 1" in g(f"COMBATPAGE {second[2]} {second[3]} 0 16")
        assert h(pack(.5))=="OK WPACK"
        assert g("COMBATINFO").split()[-1]=="1"
        assert g(f"COMBATPAGE {second[2]} {second[3]} 0 16")=="ERR combat_revision"
        assert h(pack(0,0))=="OK WPACK"
        last=g("COMBATINFO").split()
        assert last[-1]=="2"
        assert "life_ended" in g(f"COMBATPAGE {last[2]} {last[3]} 1 16")
        recent=g("COMBATRECENT")
        assert "health_changed" in recent and "life_ended" in recent and len(recent.split("|"))==3
        assert g("POS cordon 0 0 0")=="OK POS"
        assert g("COMBATINFO")=="ERR combat_unavailable"
        assert g("COMBATRECENT")=="ERR combat_unavailable"
        assert h("HIDE")=="OK HIDE"
        assert h("COMBATINFO")=="ERR combat_unavailable"
finally:
    if p.poll() is None:p.kill()
    p.wait(timeout=5)
print("PASS host-only state journal, rejection atomicity, revision and map scope")
