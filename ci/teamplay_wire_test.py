"""Teamplay over the real TCP server and bridge DLL. No native item spawn."""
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
dll.cst_clear_pose.argtypes=[]
dll.cst_ui_roster.argtypes=[C.c_char_p,C.c_uint,C.POINTER(C.c_ulonglong)]
dll.cst_teamplay_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_teamplay_signal.argtypes=[C.c_ulonglong,C.c_int]
dll.cst_teamplay_result.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(4096)
small=C.create_string_buffer(512)
def read(fn):
    return small.value.decode() if fn(small,len(small))>0 else ""
def roster():
    epoch=C.c_ulonglong()
    if dll.cst_ui_roster(buf,len(buf),C.byref(epoch))<=0:return None
    return buf.value.decode(),epoch.value
def team():
    line=read(dll.cst_teamplay_read)
    if not line:return None
    words=line.split()
    assert words[0]=="TEAMPLAY"
    n=int(words[8]);assert len(words)==9+n*2
    return tuple(map(int,words[1:8])),dict(zip(map(int,words[9::2]),map(int,words[10::2])))
def wait(fn,refresh=lambda:None):
    deadline=time.monotonic()+12
    while time.monotonic()<deadline:
        refresh();v=fn()
        if v:return v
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
        assert host("TEAMSIGNAL 2")=="ERR team_unavailable"
        def host_pose():
            assert host("POSEPROFILE marsh 1 2 3 0 2 0 csky 1").startswith("STATE ")
        host_pose()
        assert host("TEAMSIGNAL 2")=="OK TEAMSIGNAL"
        assert host("TEAMSIGNAL 3")=="ERR team_rate"
        assert host("TEAMSIGNAL 9")=="ERR team_signal"
        assert not dll.cst_teamplay_signal(0,1)
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        def pose(map_name=b"marsh"):
            assert dll.cst_pose_profile(map_name,4,2,3,0,1,1,b"stalker",1)
        pose()
        def loaded(map_name):
            row=roster()
            return row if row and "Guest "+map_name+" stalker" in row[0] else None
        _,epoch=wait(lambda:loaded("marsh"),host_pose)
        t=wait(team,host_pose)
        assert t[0]==(2,1,0,0,0,0,0)
        assert t[1]=={1:2,2:0}
        assert not dll.cst_teamplay_signal(epoch,9)
        assert dll.cst_teamplay_signal(epoch,3)
        wait(lambda:read(dll.cst_teamplay_result)=="OK TEAMSIGNAL",host_pose)
        def guest_signal():
            t=team();return t and t[1].get(2)==3
        wait(guest_signal,host_pose)
        assert host("TEAMPLAYREAD").endswith("1 2 2 3")
        assert dll.cst_clear_pose()
        assert not dll.cst_teamplay_signal(epoch,4)
        pose(b"cordon")
        _,new_epoch=wait(lambda:loaded("cordon"),host_pose)
        assert new_epoch!=epoch
        assert not dll.cst_teamplay_signal(epoch,4)
        def signal_cleared():
            t=team();return t and t[1].get(2)==0
        wait(signal_cleared,host_pose)
        assert host("HIDE")=="OK HIDE"
        def host_cleared():
            t=team();return t and t[1].get(1)==0
        wait(host_cleared)
        dll.cst_stop()
        assert not team()
        assert not dll.cst_teamplay_signal(new_epoch,1)
    print("PASS: real TCP/DLL team signal, scope, rate, stale epoch and read-only supplies")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
