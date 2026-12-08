"""CST 0.15 story journal regression over TCP and the actual bridge DLL."""
import ctypes as C
import socket
import subprocess
import sys
import time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
bridge=C.CDLL(sys.argv[2])
bridge.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
bridge.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
bridge.cst_story_submit.argtypes=[C.c_char_p]
bridge.cst_story_mark.argtypes=[C.c_char_p]
bridge.cst_story_read.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_story_status.argtypes=[C.c_char_p,C.c_uint]
bridge.cst_stop.restype=None
buf=C.create_string_buffer(16384)
def wait(fn):
    for _ in range(160):
        v=fn()
        if v:return v
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():
    return buf.value.decode() if bridge.cst_story_read(buf,len(buf))>0 else ""
def status():
    return buf.value.decode() if bridge.cst_story_status(buf,len(buf))>0 else ""
def rev(s):return int(s.split()[1])
try:
    assert "Clear Sky Together 0.79.0" in server.stdout.readline()
    with ExitStack() as stack:
        def conn(name):
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
            f=stack.enter_context(sock.makefile("rwb"))
            def cmd(s):
                f.write((s+"\n").encode());f.flush();return f.readline().decode().strip()
            assert cmd("JOIN "+name).startswith("OK JOIN ")
            return cmd
        host=conn("Host");guest=conn("Guest")
        assert host("POS marsh 0 0 0")=="OK POS"
        assert guest("POS marsh 1 0 0")=="OK POS"
        scan="STORYSCAN marsh 1 intro 2 intro 0 1 112 side 1 0 1"
        changed=scan.replace("112","122")
        assert host(scan)=="OK STORYSCAN"
        assert guest(changed)=="OK STORYSCAN"
        v=guest("STORYREAD")
        assert "P 1 0 marsh 1 intro 2" in v and "P 2 0 marsh 1 intro 2" in v
        assert guest("STORYREADY "+str(rev(v))+" 1")=="ERR story_not_aligned"
        assert host(scan.replace("marsh","cordon"))=="ERR invalid_story"
        assert host(scan.replace("112","119"))=="ERR invalid_story"
        assert host(scan.replace("side 1 0 1","intro 1 0 1"))=="ERR invalid_story"
        assert host(scan.replace("intro 0 1 112","intro 0 8 112"))=="ERR invalid_story"
        assert guest("STORYREAD")==v
        assert guest(scan)=="OK STORYSCAN"
        v=host("STORYREAD");r=rev(v)
        assert host("STORYREADY "+str(r)+" 1")=="OK STORYREADY"
        assert guest("STORYREADY "+str(r)+" 1")=="ERR stale_story"
        assert guest("STORYREADY "+str(rev(guest("STORYREAD")))+" 1")=="OK STORYREADY"
        v=host("STORYREAD")
        assert "P 1 1 marsh" in v and "P 2 1 marsh" in v
        assert host(scan)=="OK STORYSCAN"
        assert host("STORYREAD")==v
        assert host(changed)=="OK STORYSCAN"
        v=guest("STORYREAD")
        assert "P 1 0 marsh" in v and "P 2 0 marsh" in v and "intro task 1 1" in v
        assert guest("POS cordon 1 0 0")=="OK POS"
        assert " P 2 " not in host("STORYREAD")
        assert guest("POS marsh 1 0 0")=="OK POS"
        assert guest(changed)=="OK STORYSCAN"
        # Third client exercises real asynchronous bridge, not a mock.
        assert bridge.cst_start(b"127.0.0.1",port,b"Tester")
        assert bridge.cst_tick(b"marsh",1,0,0)
        wait(lambda:bridge.cst_story_submit(changed.encode()))
        wait(lambda:"P 3 0 marsh" in snapshot())
        # Refresh host and guest telemetry to keep them live during bridge test.
        assert host(changed)=="OK STORYSCAN"
        assert guest(changed)=="OK STORYSCAN"
        v=wait(lambda:snapshot() if "P 1 0 marsh" in snapshot() else "")
        assert bridge.cst_story_mark(("STORYREADY "+str(rev(v))+" 1").encode())
        assert wait(status)=="OK STORYREADY"
        wait(lambda:"P 3 1 marsh" in snapshot())
        assert host("HIDE")=="OK HIDE"
        wait(lambda:" P 1 " not in snapshot() and snapshot().startswith("STORY "))
        assert host("POS marsh 0 0 0")=="OK POS"
        assert host(changed)=="OK STORYSCAN"
        time.sleep(4.5)
        assert " P 1 " not in host("STORYREAD")
        bridge.cst_stop()
    print("PASS: real story snapshots, objective mismatch, revisions, host history, readiness, map scope, expiry and DLL transport")
finally:
    bridge.cst_stop();server.terminate();server.wait(timeout=5)
