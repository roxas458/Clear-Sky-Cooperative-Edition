"""Campaign consensus and strict travel against the real TCP server and DLL."""
from release_package import VERSION
import ctypes as C
import pathlib
import socket
import subprocess
import sys
import time
from contextlib import ExitStack

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_pose_profile.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float,C.c_float,C.c_uint,C.c_uint,C.c_char_p,C.c_uint]
dll.cst_story_submit.argtypes=[C.c_char_p]
dll.cst_story_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_ui_roster.argtypes=[C.c_char_p,C.c_uint,C.POINTER(C.c_ulonglong)]
dll.cst_ui_ready.argtypes=[C.c_ulonglong,C.c_int]
dll.cst_story_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_campaign_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_campaign_mode.argtypes=[C.c_ulonglong,C.c_int]
dll.cst_travel_begin.argtypes=[C.c_char_p]
dll.cst_travel_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
story_buf=C.create_string_buffer(256*1024)
buf=C.create_string_buffer(4096)
small=C.create_string_buffer(512)
packet="STORYSCAN marsh 1 intro 1 intro 0 1 112"
mismatch="STORYSCAN marsh 1 intro 1 intro 0 1 122"
route="marsh gate_123_456_7_8"
def text(fn,b):
    return b.value.decode() if fn(b,len(b))>0 else ""
def roster():
    epoch=C.c_ulonglong()
    return (buf.value.decode(),epoch.value) if dll.cst_ui_roster(buf,len(buf),C.byref(epoch))>0 else None
def campaign():
    return text(dll.cst_campaign_read,small)
def travel():
    return text(dll.cst_travel_status,small)
def journal():
    return text(dll.cst_story_read,story_buf)
def wait(fn,refresh=lambda:None):
    deadline=time.monotonic()+12
    while time.monotonic()<deadline:
        refresh()
        val=fn()
        if val:return val
        time.sleep(.08)
    raise AssertionError("timed out")

try:
    assert f"Clear Sky Together {VERSION} |" in proc.stdout.readline()
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        def host_pose():
            assert host("POSEPROFILE marsh 1 2 3 0 2 0 csky 1").startswith("STATE ")
        def host_refresh():
            host_pose()
            assert host(packet)=="OK STORYSCAN"
        host_refresh()
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_pose_profile(b"marsh",4,2,3,0,1,1,b"stalker",1)
        def refresh(local):
            host_refresh()
            dll.cst_story_submit(local.encode())
        def loaded():
            r=roster()
            return r if r and "Guest marsh stalker" in r[0] else None
        _,epoch=wait(loaded,lambda:refresh(mismatch))
        wait(lambda:campaign().endswith("1 6 2 5"),lambda:refresh(mismatch))
        assert not dll.cst_campaign_mode(epoch,1)
        assert host("CAMPAIGNMODE 0 1")=="OK CAMPAIGN ON"
        assert host("CAMPAIGNMODE 0 1")=="ERR campaign_mode_changed"
        assert host("TRAVEL BEGIN 1 "+route)=="TRAVEL WAIT 1/2"
        assert dll.cst_travel_begin(route.encode())
        wait(lambda:travel()=="TRAVEL WAIT CAMPAIGN",lambda:refresh(mismatch))
        # Change only the guest journal, then have both players give strict readiness.
        wait(lambda:campaign().endswith("1 6 2 6"),lambda:refresh(packet))
        def host_ready():
            host_refresh()
            revision=host("STORYREAD").split()[1]
            return host("STORYFULLREADY "+revision+" 1")=="OK STORYREADY"
        assert wait(host_ready)
        def host_mark_seen():
            return " P 1 1 marsh" in journal() and " P 2 0 marsh" in journal()
        wait(host_mark_seen,lambda:refresh(packet))
        assert dll.cst_ui_ready(epoch,1)
        wait(lambda:text(dll.cst_story_status,small)=="OK STORYREADY",lambda:refresh(packet))
        wait(lambda:travel()=="TRAVEL GO",lambda:refresh(packet))
        assert host("TRAVEL POLL 1")=="TRAVEL GO"
        assert host("HIDE")=="OK HIDE"
        assert travel()=="TRAVEL GO"
    print("PASS: real TCP and DLL campaign report, authorization, divergence block and strict travel grant")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
