"""Verify native stash ledger and asynchronous bridge over real TCP.

This test simulates native acknowledgements; actual X-Ray inventory mutation
must still be verified in two running games.
"""
from server_banner import check_banner
import ctypes as C
import socket,subprocess,sys,time
from contextlib import ExitStack

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(sys.argv[2])
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_pose_profile.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float,C.c_float,C.c_uint,C.c_uint,C.c_char_p,C.c_uint]
dll.cst_inventory_request.argtypes=[C.c_char_p]
dll.cst_inventory_reply.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(8192)
def wait(fn):
    for _ in range(160):
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")

def request(command):
    wait(lambda:dll.cst_inventory_request(command.encode()))
    def reply():
        n=dll.cst_inventory_reply(buf,len(buf))
        assert n>=0
        return buf.value.decode() if n else ""
    return wait(reply)

try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        def fresh():
            assert host("POSEPROFILE marsh 1 2 3 0 0 0 csky 1").startswith("STATE ")
        fresh()
        assert "items=0" in host("NINVREAD")
        assert "bandage" in host("INVREAD") # virtual ledger independent
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_pose_profile(b"marsh",50,2,3,0,0,1,b"stalker",1)
        wait(lambda:"Guest marsh 50 2 3" in host("STATE3"))
        fresh()
        assert request("NINVPUT bread")=="ERR stash_not_near_host"
        assert dll.cst_pose_profile(b"marsh",4,2,3,0,0,1,b"stalker",1)
        wait(lambda:"Guest marsh 4 2 3" in host("STATE3"))
        fresh()
        assert request("NINVPUT quest_item")=="ERR invalid_stash_item"
        ticket=request("NINVPUT bread").split()
        assert len(ticket)==5 and ticket[0]=="NINVTX" and ticket[2]=="put" and ticket[1]==ticket[3]
        deposit=ticket[1]
        assert "items=0" in host("NINVREAD")
        assert host("NINVACK "+deposit)=="ERR stash_ticket"
        assert request("NINVACK "+deposit)=="NINVOK "+deposit
        assert " | I "+deposit+" bread" in host("NINVREAD")
        assert request("NINVACK "+deposit)=="ERR stash_ticket"
        fresh()
        grant=host("NINVTAKE "+deposit).split()
        assert grant[0]=="NINVTX" and grant[2:]==["take",deposit,"bread"]
        assert request("NINVTAKE "+deposit)=="ERR stash_missing"
        assert request("NINVACK "+grant[1])=="ERR stash_ticket"
        assert host("NINVACK "+grant[1])=="NINVOK "+grant[1]
        assert "items=0" in host("NINVREAD")
        assert host("HIDE")=="OK HIDE"
        assert "FROZEN scope_changed" in request("NINVREAD")
        fresh()
        assert request("NINVPUT bread")=="ERR stash_frozen"
    print("PASS: native stash TCP/DLL tickets, proximity, duplicate claims, ownership and load freeze")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
