"""Cross-map team roster, freshness, unloading and bridge cache regression."""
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
dll.cst_party_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_clear_pose.argtypes=[]
dll.cst_stop.restype=None
buf=C.create_string_buffer(4096)
def snapshot():
    return buf.value.decode() if dll.cst_party_read(buf,len(buf))>0 else ""
def wait(fn):
    for _ in range(160):
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")

try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert host("PARTYREAD")=="PARTY 1 1 1 1 Host - - 0 0 0 1 -1 -1"
        assert host("POSEPROFILE marsh 1 2 3 0 2 0 csky 1").startswith("STATE ")
        assert host("COOPUPDATE marsh 0.9 0.8 0.1 100 0 0 1 0 0 1 0").startswith("COOP ")
        assert "Host marsh csky 1 2 3 1 90 80" in host("PARTYREAD")
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_pose_profile(b"cordon",4,2,3,0,1,1,b"stalker",1)
        wait(lambda:"Guest cordon stalker 4 2 3 1 -1 -1" in snapshot())
        assert snapshot().startswith("PARTY 2 1 2 ")
        assert dll.cst_party_read(C.create_string_buffer(4),4)==-1
        assert host("POSEPROFILE cordon 5 2 3 0 1 0 csky 1").startswith("STATE ")
        wait(lambda:"Host cordon csky 5 2 3 1 -1 -1" in snapshot())
        assert host("HIDE")=="OK HIDE"
        wait(lambda:"Host - - 0 0 0 1 -1 -1" in snapshot())
        assert host("POSEPROFILE marsh 1 2 3 0 0 0 csky 1").startswith("STATE ")
        wait(lambda:"Host marsh csky" in snapshot())
        # A silent raw client must not keep an old location indefinitely.
        time.sleep(3.2)
        wait(lambda:"Host - - 0 0 0 1 -1 -1" in snapshot())
        assert dll.cst_clear_pose()
        assert snapshot()==""
        assert dll.cst_pose_profile(b"cordon",4,2,3,0,1,1,b"stalker",1)
        wait(lambda:"Guest cordon" in snapshot())
        stream.close();sock.close()
        wait(lambda:snapshot().startswith("PARTY 2 0 1 "))
        dll.cst_stop()
        assert snapshot()==""
    print("PASS: cross-map team roster, telemetry, loading, expiry, disconnect and bridge cache")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
