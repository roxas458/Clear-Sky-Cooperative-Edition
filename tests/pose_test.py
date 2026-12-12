from server_banner import check_banner
import ctypes as C, socket, subprocess, sys, time
with socket.socket() as s:
    s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
def launch():
    p=subprocess.Popen([sys.argv[1],'127.0.0.1',str(port)],stdout=subprocess.PIPE,text=True)
    try:
        check_banner(p)
        return p
    except Exception:
        p.terminate()
        p.wait(timeout=5)
        raise
server=launch()
b=C.CDLL(sys.argv[2]); b.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]; b.cst_pose.argtypes=[C.c_char_p]+[C.c_float]*4+[C.c_uint]*2
class Pose(C.Structure):
    _fields_=[('id',C.c_uint32),('x',C.c_float),('y',C.c_float),('z',C.c_float),('yaw',C.c_float),('motion',C.c_uint32),('outfit',C.c_uint32),('name',C.c_char*49)]
assert C.sizeof(Pose)==80
b.cst_remote_poses.argtypes=[C.c_char_p,C.POINTER(Pose),C.c_uint]; b.cst_status.argtypes=[C.c_char_p,C.c_uint]; b.cst_stop.restype=None
out=(Pose*3)(); buf=C.create_string_buffer(8192)
def status(): b.cst_status(buf,len(buf)); return buf.value.decode()
def wait(fn):
    for _ in range(160):
        if fn(): return
        time.sleep(.05)
    raise AssertionError(status())
try:
    assert b.cst_start(b'127.0.0.1',port,b'Scar')
    assert not b.cst_pose(b'marsh',1,2,3,4,0,0)
    assert not b.cst_pose(b'marsh',1,2,3,0,7,0)
    assert b.cst_pose(b'marsh',1,2,3,1.25,4,2)
    wait(lambda:'Scar marsh 1 2 3 1.25 4 2' in status())
    with socket.create_connection(('127.0.0.1',port),timeout=2) as s, s.makefile('rwb') as f:
        def cmd(line): f.write((line+'\n').encode());f.flush();return f.readline().decode().strip()
        assert cmd('JOIN Friend').startswith('OK JOIN')
        assert cmd('POSE marsh 3 4 5 2 3 1')=='OK POSE'
        assert cmd('POSE marsh 3 4 5 2 3 9')=='ERR invalid_pose'
        assert 'Friend marsh 3 4 5 2 3 1' in cmd('STATE2')
        assert 'Friend marsh 3 4 5 |' in cmd('STATE') or cmd('STATE').endswith('Friend marsh 3 4 5')
        wait(lambda:b.cst_remote_poses(b'marsh',out,3)==1)
        assert out[0].name==b'Friend' and out[0].motion==3 and out[0].outfit==1 and out[0].yaw==2
        # Keep the TCP connection open but stop sending poses. The other
        # player's polling must not keep an abandoned model alive forever.
        time.sleep(3.2)
        assert "Friend marsh" not in cmd("STATE2")
        wait(lambda:b.cst_remote_poses(b'marsh',out,3)==0)
        assert cmd('POSE marsh 8 4 5 2 3 1')=='OK POSE'
        wait(lambda:b.cst_remote_poses(b'marsh',out,3)==1)
        assert out[0].x==8
        assert b.cst_clear_pose()
        wait(lambda:'Scar marsh' not in cmd('STATE2'))
    assert b.cst_pose(b'marsh',1,2,3,0,1,0)
    server.terminate();server.wait(timeout=5)
    wait(lambda:not status().startswith('STATE '))
    # Restart using the same port; the old connection is gone.
    server=launch()
    wait(lambda:'Scar marsh 1 2 3 0 1 0' in status())
    b.cst_stop(); assert status()=='OFFLINE'
    print('PASS: pose protocol, legacy state, ABI, invalid pose, hide, reconnect')
finally:
    b.cst_stop()
    if server.poll() is None: server.terminate();server.wait(timeout=5)
