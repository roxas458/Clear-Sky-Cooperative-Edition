"""Manual TCP + bridge test: atomic identities, legacy ABI, map/hide/reincarnation."""
import ctypes as C
import pathlib
import socket
import subprocess
import sys
import time
from server_ready import wait_ready

class Replica(C.Structure):
    _fields_=[("id",C.c_uint32),("x",C.c_float),("y",C.c_float),("z",C.c_float),
              ("yaw",C.c_float),("motion",C.c_uint32),("outfit",C.c_uint32),
              ("name",C.c_char*49),("faction",C.c_char*49),("alive",C.c_uint32),
              ("binding",C.c_uint64),("incarnation",C.c_uint64)]
assert C.sizeof(Replica)==152
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve()),"127.0.0.1",str(port),"Host"],
    stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
dll=C.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_pose_replica.argtypes=[C.c_char_p]+[C.c_float]*4+[C.c_uint]*2+[C.c_char_p,C.c_uint,C.c_uint,C.c_ulonglong]
dll.cst_remote_replicas.argtypes=[C.c_char_p,C.POINTER(Replica),C.c_uint]
dll.cst_remote_replicas.restype=C.c_int
dll.cst_stop.restype=None
peers=(Replica*3)()
try:
    wait_ready(proc,port)
    with socket.create_connection(("127.0.0.1",port),timeout=5) as s,s.makefile("rwb") as stream:
        def cmd(line):
            stream.write((line+"\n").encode("ascii"));stream.flush();return stream.readline().decode().strip()
        assert cmd("JOIN Host").startswith("OK JOIN ")
        def host(x,inc,alive=1,map="marsh"):
            reply=cmd(f"POSEACTOR2 {map} {x} 0 0 0 1 0 csky {alive} 0 {inc}")
            assert reply.startswith("STATE "),reply
            row=next(row.split() for row in reply.split("|")[1:] if row.split()[0:3]==["P","1","Host"])
            return int(row[-2])
        first=host(0,1)
        assert first>0
        assert cmd("STATE3").split("|")[1].split()[-2:]==["csky","1"]
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        def wait(predicate,refresh):
            for _ in range(100):
                assert dll.cst_pose_replica(b"marsh",3.,0.,0.,0.,1,0,b"csky",1,0,1)
                refresh()
                count=dll.cst_remote_replicas(b"marsh",peers,3)
                if predicate(count):return
                time.sleep(.05)
            raise AssertionError("Replica state not observed")
        wait(lambda n:n==1 and peers[0].binding==first,lambda:host(0,1))
        second=host(1,2)
        assert second!=first
        wait(lambda n:n==1 and peers[0].binding==second and peers[0].incarnation==2 and peers[0].x==1,lambda:host(1,2))
        assert cmd("POSEACTOR2 marsh 0 0 0 0 1 0 csky 1 0 1")=="ERR actor_binding"
        wait(lambda n:n==0,lambda:host(1,2,0))
        assert "marsh dead" in cmd("ACTORLIFE")
        recovered=host(1,2)
        assert recovered!=second
        wait(lambda n:n==1 and peers[0].binding==recovered,lambda:host(1,2))
        third=host(2,3)
        wait(lambda n:n==1 and peers[0].binding==third,lambda:host(2,3))
        wait(lambda n:n==0,lambda:host(2,3,map="cordon"))
        fourth=host(3,4)
        wait(lambda n:n==1 and peers[0].binding==fourth,lambda:host(3,4))
        assert cmd("HIDE")=="OK HIDE"
        assert "marsh hidden" in cmd("ACTORLIFE")
        wait(lambda n:n==0,lambda:None)
        assert cmd("POSEACTOR2 marsh 0 0 0 0 1 0 csky 1 0 3")=="ERR actor_binding"
        fifth=host(3,4)
        assert fifth!=fourth
        wait(lambda n:n==1 and peers[0].binding==fifth,lambda:host(3,4))
finally:
    dll.cst_stop()
    if proc.poll() is None:proc.kill()
    proc.wait(timeout=5)
print("PASS atomic native observation and replica bridge lifecycle")
