"""Real TCP test of detailed NPC snapshots and host authority."""
from server_banner import check_banner
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0))
    port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
try:
    check_banner(server)
    with ExitStack() as stack:
        def conn():
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
            f=stack.enter_context(sock.makefile("rwb"))
            def cmd(s):
                f.write((s+"\n").encode())
                f.flush()
                return f.readline().decode().strip()
            return cmd
        host=conn(); guest=conn()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert guest("JOIN Guest")=="OK JOIN 2 1"
        assert host("POS marsh 0 0 0")=="OK POS"
        assert guest("POS marsh 1 0 0")=="OK POS"
        row=r"WENTITY 10 npc marsh team_1 1 2 3 1 D 101 stalker guide actors\stalker_nebo\stalker_nebo_1.ogf 1.25 0.75"
        pack="WPACK WBEGIN|WMETA 123 clear|"+row+"|WCOMMIT"
        assert guest(pack)=="ERR host_only"
        assert host(pack)=="OK WPACK"
        snap=guest("WORLD")
        assert "D 101 stalker guide" in snap and "1.25 0.75" in snap
        assert host(pack.replace("0.75","5"))=="ERR invalid_pack"
        assert host(pack.replace(r"actors\stalker_nebo\stalker_nebo_1.ogf",r"actors\..\bad.ogf"))=="ERR invalid_pack"
        assert host(pack.replace("npc marsh","npc cordon"))=="ERR invalid_scope"
        assert guest("WORLD")==snap
        # The older staged protocol must enforce the same map boundary.
        assert host("WBEGIN")=="OK WBEGIN"
        assert host("WMETA 124 clear")=="OK WMETA"
        assert host(row.replace("npc marsh","npc cordon"))=="OK WENTITY"
        assert host("WCOMMIT")=="ERR invalid_scope"
        assert guest("WORLD")==snap
        assert host("WABORT")=="OK WABORT"
        assert host(pack.replace("123 clear","125 fog"))=="OK WPACK"
        assert guest("WORLD").startswith("WORLD 2 1 125 fog")
        assert guest("WORLD")==host("WORLD")
        assert host("POS cordon 0 0 0")=="OK POS"
        assert " | E " not in guest("WORLD")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(pack)=="OK WPACK"
        time.sleep(5.2)
        assert " | E " not in guest("WORLD")
        assert host(pack)=="OK WPACK"
        assert host("HIDE")=="OK HIDE"
        assert " | E " not in guest("WORLD")
    print("PASS: detailed wire snapshot, permissions, rejection atomicity, map scope, expiry and hide")
finally:
    server.terminate()
    server.wait(timeout=5)
