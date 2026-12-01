"""Manual CI: real TCP and DLL observation path, no engine process."""
import ctypes
import pathlib
import socket
import subprocess
import sys
import time
from release_package import VERSION
from server_ready import wait_ready
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
    stdout=subprocess.PIPE,text=True)
dll=ctypes.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[ctypes.c_char_p,ctypes.c_uint,ctypes.c_char_p]
dll.cst_start.restype=ctypes.c_int
dll.cst_pose_actor.argtypes=[ctypes.c_char_p]+[ctypes.c_float]*4+[ctypes.c_uint]*2+[
    ctypes.c_char_p,ctypes.c_uint,ctypes.c_uint,ctypes.c_ulonglong]
dll.cst_pose_actor.restype=ctypes.c_int
try:
    wait_ready(proc, port)
    with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as stream:
        def cmd(line):
            stream.write((line+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert cmd("JOIN Host").startswith("OK JOIN ")
        assert cmd("POSEACTOR marsh 0 0 0 0 0 0 csky 1 65535 1")=="ERR actor_identity"
        assert cmd("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 1").startswith("STATE ")
        assert cmd("ACTORREAD").startswith("ACTORREAD 1 1 | ")
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        result=""
        for _ in range(60):
            assert dll.cst_pose_actor(b"marsh",1.,0.,0.,0.,0,0,b"csky",1,0,1)
            result=cmd("ACTORREAD")
            if result.startswith("ACTORREAD 1 2 | "):break
            # Keep the host observation fresh.
            cmd("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 1")
            time.sleep(.1)
        assert result.startswith("ACTORREAD 1 2 | "),result
        rows=[r.strip().split() for r in result.split("|")[1:]]
        assert rows[0][2]!=rows[1][2] and rows[0][3]==rows[1][3]=="0"
        assert cmd("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 2").startswith("STATE ")
        assert cmd("POSEACTOR marsh 0 0 0 0 0 0 csky 1 0 1")=="ERR actor_binding"
        assert cmd("HIDE").startswith("OK")
        assert cmd("ACTORREAD").startswith("ACTORREAD 1 1 | ")
        dll.cst_stop()
        for _ in range(60):
            if cmd("ACTORREAD")=="ACTORREAD 1 0":break
            time.sleep(.1)
        else:raise AssertionError("disconnect did not remove binding")
finally:
    dll.cst_stop()
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS native actor wire, DLL path, duplicate local ID isolation, incarnation and disconnect")
