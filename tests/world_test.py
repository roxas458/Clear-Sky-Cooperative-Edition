from server_banner import check_banner
import socket, subprocess, sys, time, ctypes as C
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0)); port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],'127.0.0.1',str(port)],stdout=subprocess.PIPE,text=True)
lib=C.CDLL(sys.argv[2]);lib.cst_start.argtypes=[C.c_char_p,C.c_uint,C.c_char_p]
lib.cst_world_submit.argtypes=[C.c_char_p]
for f in [lib.cst_world_read,lib.cst_world_status]: f.argtypes=[C.c_char_p,C.c_uint]
def get(f=lib.cst_world_read):
    b=C.create_string_buffer(32768); assert f(b,len(b))>=0;return b.value.decode()
def wait(fn):
    deadline=time.monotonic()+8
    while time.monotonic()<deadline:
        v=fn()
        if v:return v
        time.sleep(.025)
    raise AssertionError('timeout')
try:
    check_banner(server)
    with ExitStack() as stack:
        def conn():
            s=stack.enter_context(socket.create_connection(('127.0.0.1',port),timeout=3));f=stack.enter_context(s.makefile('rwb'))
            def cmd(line):f.write((line+'\n').encode());f.flush();return f.readline().decode().strip()
            return s,f,cmd
        a,af,h=conn();b,bf,c=conn()
        assert h('JOIN Host')=='OK JOIN 1 1'; assert c('JOIN Guest')=='OK JOIN 2 1'
        assert c('WPACK WBEGIN|WMETA 1 rain|WCOMMIT')=='ERR host_only';assert c('WBEGIN')=='ERR host_only';assert h('WBEGIN')=='OK WBEGIN';assert h('WCOMMIT')=='ERR missing_meta'
        assert h('WMETA -1 rain')=='ERR invalid_meta';assert h('WMETA 12345 rain')=='OK WMETA'
        assert h('WENTITY 10 npc marsh clear_sky 1 2 3 1')=='OK WENTITY'
        assert h('WENTITY 10 npc marsh clear_sky 4 5 6 1')=='OK WENTITY'
        assert h('WENTITY 11 mutant marsh none 7 8 9 1')=='OK WENTITY'
        assert h('WENTITY 12 npc marsh none nan 1 2 1')=='ERR invalid_entity'
        assert h('WSQUAD 3 clear_sky marsh base')=='OK WSQUAD';assert h('WFACTION clear_sky 15')=='OK WFACTION'
        assert c('WORLD')=='WORLD 0 0 0 unknown';assert h('WCOMMIT')=='OK WCOMMIT'
        snap=c('WORLD');assert snap.startswith('WORLD 1 1 12345 rain');assert snap.count(' | E 10 ')==1 and '4 5 6 1' in snap and ' | S 3 clear_sky marsh base' in snap and ' | G clear_sky 15' in snap
        assert lib.cst_start(b'127.0.0.1',port,b'Bridge')==1;assert lib.cst_world_enable(1)==1
        wait(lambda:get()==snap);assert lib.cst_world_submit(b'WBEGIN\nWMETA 1 rain\nWCOMMIT')==0
        assert h('WPACK WBEGIN|WMETA 1 rain|WENTITY 1 bad marsh none 0 0 0 1|WCOMMIT')=='ERR invalid_pack';assert c('WORLD')==snap
        assert h('WBEGIN')=='OK WBEGIN';assert h('WMETA 200 fog')=='OK WMETA';assert h('WABORT')=='OK WABORT';assert c('WORLD')==snap
        assert h('WBEGIN')=='OK WBEGIN';assert h('WMETA 200 fog')=='OK WMETA'
        for i in range(1,2049):assert h(f'WENTITY {i} npc marsh none 1 2 3 1')=='OK WENTITY'
        assert h('WENTITY 2049 npc marsh none 1 2 3 1')=='ERR entity_limit'
        # Disconnect with an incomplete transaction: no stale state or pending writes survive migration.
        af.close();a.close();wait(lambda:c('WORLD')=='WORLD 2 0 0 unknown')
        assert c('WCOMMIT')=='ERR no_transaction';assert c('WBEGIN')=='OK WBEGIN';assert c('WMETA 300 clear')=='OK WMETA';assert c('WCOMMIT')=='OK WCOMMIT'
        wait(lambda:get()=='WORLD 3 2 300 clear')
        bf.close();b.close();wait(lambda:get()=='WORLD 4 0 0 unknown')
        assert lib.cst_world_submit(b'WBEGIN\nWMETA 10 rain')==0
        assert lib.cst_world_role()==2
        batch='WBEGIN\nWMETA 400 sunny\n'+'\n'.join(f'WENTITY {i} npc marsh none 1 2 3 1' for i in range(1,129))+'\nWCOMMIT'
        assert lib.cst_world_submit(batch.encode())==1
        wait(lambda:get().startswith('WORLD 5 3 400 sunny'))
        assert get(lib.cst_world_status)=='COMMITTED'
        assert get().count(' | E ')==128
        tiny=C.create_string_buffer(2);assert lib.cst_world_read(tiny,2)==-1
    print('PASS: world atomicity, host permissions, duplicate IDs, validation, limits, abort, host migration, bridge read/write')
finally:
    lib.cst_stop();server.terminate();server.wait(timeout=5)
