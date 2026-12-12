"""Verify full journal readiness and expanded objective events over TCP/DLL."""
from server_banner import check_banner
import ctypes as C
import socket,subprocess,sys,time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
dll=C.CDLL(sys.argv[2])
dll.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
dll.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]
dll.cst_story_submit.argtypes=[C.c_char_p]
dll.cst_story_mark.argtypes=[C.c_char_p]
dll.cst_story_read.argtypes=[C.c_char_p,C.c_uint]
dll.cst_story_status.argtypes=[C.c_char_p,C.c_uint]
dll.cst_stop.restype=None
buf=C.create_string_buffer(256*1024)
status_buf=C.create_string_buffer(256)
def wait(fn):
    for _ in range(160):
        result=fn()
        if result:return result
        time.sleep(.05)
    raise AssertionError("timed out")
def snapshot():
    return buf.value.decode() if dll.cst_story_read(buf,len(buf))>0 else ""
def status():
    return status_buf.value.decode() if dll.cst_story_status(status_buf,len(status_buf))>0 else ""
def rev(s):return int(s.split()[1])
try:
    check_banner(proc)
    with ExitStack() as stack:
        sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
        stream=stack.enter_context(sock.makefile("rwb"))
        def host(s):
            stream.write((s+"\n").encode());stream.flush()
            return stream.readline().decode().strip()
        assert host("JOIN Host")=="OK JOIN 1 1"
        assert host("POS marsh 0 0 0")=="OK POS"
        # Large valid journals, exceeding the old 4096-byte upload limit.
        rows=["intro 0 1 112"]
        rows += [f"side_{i:03d}_"+"a"*40+" 1 0 1" for i in range(100)]
        packet="STORYSCAN marsh 1 intro "+str(len(rows))+" "+" ".join(rows)
        mismatch=packet[:-1]+"2"
        assert len(packet)>4096
        assert host(packet)=="OK STORYSCAN"
        assert dll.cst_start(b"127.0.0.1",port,b"Guest")
        assert dll.cst_tick(b"marsh",2,0,0)
        wait(lambda:dll.cst_story_submit(mismatch.encode()))
        v=wait(lambda:snapshot() if " P 2 0 marsh" in snapshot() else "")
        assert dll.cst_story_mark(("STORYFULLREADY "+str(rev(v))+" 1").encode())
        assert wait(status)=="ERR story_full_not_aligned"
        assert host(packet)=="OK STORYSCAN"
        assert dll.cst_story_submit(packet.encode())
        v=wait(lambda:snapshot() if snapshot().count(rows[-1])==2 else "")
        assert dll.cst_story_mark(("STORYFULLREADY "+str(rev(v))+" 1").encode())
        assert wait(status)=="OK STORYREADY"
        wait(lambda:" P 2 1 marsh" in snapshot())
        changed=packet.replace("intro 0 1 112","intro 0 2 122",1)
        assert host(changed)=="OK STORYSCAN"
        v=wait(lambda:snapshot() if "intro objective 1_1 1_2" in snapshot() else "")
        assert "intro selection 1 2" in v and " P 2 0 marsh" in v
        assert host("HIDE")=="OK HIDE"
        wait(lambda:snapshot().startswith("STORY ") and " P 1 " not in snapshot())
    print("PASS: expanded journal upload, full readiness, objective events, selection and HIDE")
finally:
    dll.cst_stop();proc.terminate();proc.wait(timeout=5)
