from server_banner import check_banner
import ctypes as C, socket, subprocess, sys, time
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0)); port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],'127.0.0.1',str(port)],stdout=subprocess.PIPE,text=True)
b=C.CDLL(sys.argv[2]); b.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]; b.cst_tick.argtypes=[C.c_char_p,C.c_float,C.c_float,C.c_float]; b.cst_status.argtypes=[C.c_char_p,C.c_uint]; b.cst_stop.restype=None
class Remote(C.Structure):
    _fields_=[('id',C.c_uint32),('x',C.c_float),('y',C.c_float),('z',C.c_float),('name',C.c_char*49)]
b.cst_remote_players.argtypes=[C.c_char_p,C.POINTER(Remote),C.c_uint]
b.cst_remote_players.restype=C.c_int
peers=(Remote*3)()
def remotes(level=b'marsh'): return b.cst_remote_players(level,peers,3)
buf=C.create_string_buffer(8192)
def status(): b.cst_status(buf,len(buf)); return buf.value.decode()
def wait(fn):
    for _ in range(100):
        if fn(): return
        time.sleep(.05)
    raise AssertionError(status())
try:
    check_banner(server)
    assert not b.cst_start(b'127.0.0.1',port,b'bad name')
    assert b.cst_start(b'127.0.0.1',port,b'Scar')
    assert not b.cst_tick(b'marsh',float('nan'),0,0)
    assert b.cst_tick(b'marsh',10,20,30)
    wait(lambda:'Scar marsh 10 20 30' in status())
    with socket.create_connection(('127.0.0.1',port),timeout=2) as s, s.makefile('rwb') as f:
        def cmd(line): f.write((line+'\n').encode()); f.flush(); return f.readline().decode().strip()
        assert cmd('JOIN Friend')=='OK JOIN 2 1'
        assert remotes()==0
        assert cmd('POS marsh 4 5 6')=='OK POS'
        wait(lambda:'Friend marsh 4 5 6' in status())
        wait(lambda:remotes()==1)
        assert peers[0].id==2 and peers[0].name==b'Friend' and peers[0].x==4
        assert remotes(b'cordon')==0
        assert cmd('POS cordon 7 8 9')=='OK POS'
        wait(lambda:remotes(b'cordon')==1)
        assert remotes()==0
        assert b.cst_tick(b'cordon',1,2,3)
        wait(lambda:'Scar cordon 1 2 3' in cmd('STATE'))
        b.cst_stop(); assert status()=='OFFLINE' and remotes()==0
        wait(lambda:cmd('STATE').startswith('STATE 2'))
    assert b.cst_start(b'127.0.0.1',port,b'Scar')
    wait(lambda:status().startswith('STATE '))
    server.terminate(); server.wait(timeout=5)
    wait(lambda:status() in ('RECONNECTING','CONNECTING') or status().startswith('ERROR '))
    b.cst_stop(); assert status()=='OFFLINE' and remotes()==0
    print('PASS: bridge validation, two-way state, level changes, disconnect, restart, server loss')
finally:
    b.cst_stop()
    if server.poll() is None: server.terminate(); server.wait(timeout=5)
