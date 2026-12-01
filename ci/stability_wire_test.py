"""Real server and DLL: stale UI epochs, map unload and fresh journal gates."""
from release_package import VERSION
import ctypes as C
import pathlib
import socket
import subprocess
import sys
import tempfile
import time
from contextlib import ExitStack

with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_pose_profile.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float,C.c_float,C.c_uint,C.c_uint,C.c_char_p,C.c_uint]
dll.cst_clear_pose.argtypes=[]
dll.cst_ui_roster.argtypes=[C.c_char_p,C.c_uint,C.POINTER(C.c_ulonglong)]
dll.cst_ui_ready.argtypes=[C.c_ulonglong,C.c_int]
dll.cst_ui_fetch.argtypes=[C.c_ulonglong,C.c_char_p]
dll.cst_story_submit.argtypes=[C.c_char_p]
dll.cst_story_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_story_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_checkpoint_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None

def wait(fn):
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        val=fn()
        if val:return val
        time.sleep(.05)
    raise AssertionError("timed out")

buf=C.create_string_buffer(4096)
story_buf=C.create_string_buffer(256*1024)
result=C.create_string_buffer(256)
def roster():
    epoch=C.c_ulonglong()
    if dll.cst_ui_roster(buf,len(buf),C.byref(epoch))<=0:return None
    return (buf.value.decode(),epoch.value)
def loaded():
    row=roster()
    return row if row and "Guest marsh stalker" in row[0] else None
def story():
    return story_buf.value.decode() if dll.cst_story_read(story_buf,len(story_buf))>0 else ""
def story_result():
    return result.value.decode() if dll.cst_story_status(result,len(result))>0 else ""
def checkpoint_result():
    return result.value.decode() if dll.cst_checkpoint_status(result,len(result))>0 else ""
def pose():
    return dll.cst_pose_profile(b"marsh",4,2,3,0,1,1,b"stalker",1)

try:
    assert f"Clear Sky Together {VERSION} |" in proc.stdout.readline()
    with ExitStack() as stack:
        tmp=stack.enter_context(tempfile.TemporaryDirectory())
        target=str(pathlib.Path(tmp)).encode()
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert host("POSEPROFILE marsh 1 2 3 0 2 0 csky 1").startswith("STATE ")
        assert not dll.cst_ui_ready(0,1)
        assert not dll.cst_ui_fetch(0,target)
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert pose()
        _,epoch=wait(loaded)
        assert not dll.cst_ui_ready(epoch,1) # no fresh local journal
        assert dll.cst_ui_fetch(epoch,target)
        wait(lambda:checkpoint_result()=="ERR no_checkpoint")
        assert dll.cst_clear_pose()
        assert not dll.cst_ui_fetch(epoch,target)
        assert not dll.cst_ui_ready(epoch,1)
        assert pose()
        _,new_epoch=wait(loaded)
        assert new_epoch!=epoch
        assert not dll.cst_ui_fetch(epoch,target)
        assert not dll.cst_ui_ready(epoch,1)
        packet="STORYSCAN marsh 1 intro 1 intro 0 1 112"
        assert host(packet)=="OK STORYSCAN"
        wait(lambda:dll.cst_story_submit(packet.encode()))
        wait(lambda:" P 2 0 marsh" in story())
        assert not dll.cst_ui_ready(epoch,1)
        assert not dll.cst_ui_ready(new_epoch,2)
        assert dll.cst_ui_ready(new_epoch,1)
        assert wait(story_result)=="OK STORYREADY"
        wait(lambda:" P 2 1 marsh" in story())
        dll.cst_stop()
        assert not roster()
        assert not dll.cst_ui_fetch(new_epoch,target)
        assert not dll.cst_ui_ready(new_epoch,1)
        assert not list(pathlib.Path(tmp).iterdir())
    print("PASS: real DLL session epoch, unload, guarded fetch and journal readiness")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
