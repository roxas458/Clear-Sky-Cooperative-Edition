"""Verify live faction changes, death flag, hide and old ABI with real DLL/server."""
from server_banner import check_banner
import ctypes as C
import socket,subprocess,sys,time
from contextlib import ExitStack

class Presence(C.Structure):
    _fields_=[("id",C.c_uint32),("x",C.c_float),("y",C.c_float),("z",C.c_float),
              ("yaw",C.c_float),("motion",C.c_uint32),("outfit",C.c_uint32),
              ("name",C.c_char*49),("faction",C.c_char*49),("alive",C.c_uint32)]

class Legacy(C.Structure):
    _fields_=[("id",C.c_uint32),("x",C.c_float),("y",C.c_float),("z",C.c_float),
              ("yaw",C.c_float),("motion",C.c_uint32),("outfit",C.c_uint32),("name",C.c_char*49)]
assert C.sizeof(Presence)==132 and C.sizeof(Legacy)==80
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(sys.argv[2])
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_pose_profile.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float,C.c_float,C.c_uint,C.c_uint,C.c_char_p,C.c_uint]
dll.cst_remote_presence.argtypes=[C.c_char_p,C.POINTER(Presence),C.c_uint]
dll.cst_remote_poses.argtypes=[C.c_char_p,C.POINTER(Legacy),C.c_uint]
dll.cst_stop.restype=None
peers=(Presence*3)()
def wait(fn):
    for _ in range(160):
        value=fn()
        if value:return value
        time.sleep(.05)
    raise AssertionError("timed out")

try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def cmd(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert cmd("JOIN Host").startswith("OK JOIN ")
        assert cmd("POSEPROFILE marsh 1 2 3 0 2 0 stalker 1").startswith("STATE ")
        assert "Host marsh 1 2 3 0 2 0 stalker 1" in cmd("STATE3")
        assert "stalker" not in cmd("STATE2")
        assert cmd("POSEPROFILE marsh 1 2 3 0 2 0 stalker 2")=="ERR invalid_profile"
        assert cmd("POSEPROFILE marsh 1 2 3 0 2 0 bad! 1")=="ERR invalid_profile"
        assert "Host marsh 1 2 3 0 2 0 stalker 1" in cmd("STATE3")
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_pose_profile(b"marsh",4,2,3,0,1,1,b"csky",1)
        wait(lambda:"Guest marsh 4 2 3 0 1 1 csky 1" in cmd("STATE3"))
        def found(faction,alive):
            n=dll.cst_remote_presence(b"marsh",peers,3)
            return n==1 and peers[0].name==b"Host" and peers[0].faction==faction and peers[0].alive==alive
        wait(lambda:found(b"stalker",1))
        legacy=(Legacy*3)()
        assert dll.cst_remote_poses(b"marsh",legacy,3)==1 and legacy[0].name==b"Host"
        assert cmd("POSEPROFILE marsh 1 2 3 0 2 0 dolg 1").startswith("STATE ")
        wait(lambda:found(b"dolg",1))
        assert cmd("POSEPROFILE marsh 1 2 3 0 0 0 dolg 0").startswith("STATE ")
        wait(lambda:found(b"dolg",0))
        assert cmd("HIDE")=="OK HIDE"
        wait(lambda:dll.cst_remote_presence(b"marsh",peers,3)==0)
    print("PASS: native community metadata, live updates, life flag, HIDE, validation and legacy ABI")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
