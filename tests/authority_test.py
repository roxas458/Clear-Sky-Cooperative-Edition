"""Fixed host can reconnect; guests never inherit authority."""
from server_banner import check_banner
import socket, subprocess, sys, time
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(('127.0.0.1',0)); port=reserve.getsockname()[1]
server=subprocess.Popen([sys.argv[1],'127.0.0.1',str(port),'Host'],stdout=subprocess.PIPE,text=True)
try:
    check_banner(server)
    with ExitStack() as stack:
        def conn():
            s=stack.enter_context(socket.create_connection(('127.0.0.1',port),timeout=3)); f=stack.enter_context(s.makefile('rwb'))
            def cmd(line):
                f.write((line+'\n').encode());f.flush();return f.readline().decode().strip()
            return s,f,cmd
        g,gf,guest=conn()
        assert guest('JOIN Guest')=='OK JOIN 1 0'
        assert guest('FLAG intro 1')=='ERR host_only'
        assert guest('WBEGIN')=='ERR host_only'
        assert 'host=0 policy=fixed' in guest('DIAG')
        g2,g2f,guest2=conn();g3,g3f,guest3=conn();g4,g4f,guest4=conn()
        assert guest2('JOIN Guest2')=='OK JOIN 2 0'
        assert guest3('JOIN Guest3')=='OK JOIN 3 0'
        assert guest4('JOIN Guest4')=='ERR full'
        g4f.close();g4.close()
        h,hf,host=conn()
        assert host('JOIN Host')=='OK JOIN 4 4'
        assert host('WPACK WBEGIN|WMETA 1 rain|WENTITY 1 npc marsh none 0 0 0 1|WCOMMIT')=='OK WPACK'
        assert host('FLAG intro 1')=='OK FLAG'
        assert 'owner=4 entities=1' in guest('DIAG')
        assert host('WBEGIN')=='OK WBEGIN'
        hf.close();h.close()
        for _ in range(100):
            if 'host=0 policy=fixed' in guest('DIAG'):break
            time.sleep(.02)
        else: raise AssertionError('host did not disconnect')
        assert guest('WORLD')=='WORLD 2 0 0 unknown'
        assert 'F intro' not in guest('STATE')
        assert guest('WCOMMIT')=='ERR host_only'
        h2,hf2,host2=conn()
        assert host2('JOIN Host')=='OK JOIN 5 5'
        assert host2('WCOMMIT')=='ERR no_transaction'
        assert host2('WPACK WBEGIN|WMETA 2 fog|WCOMMIT')=='OK WPACK'
        assert guest('WORLD')=='WORLD 3 5 2 fog'
    print('PASS: fixed authority, guest-first, host loss, invalidation and reconnect')
finally:
    server.terminate();server.wait(timeout=5)
