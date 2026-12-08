"""Synthetic snapshots only. Run host first, then guest in another terminal."""
import argparse, socket, time
p=argparse.ArgumentParser();p.add_argument('role',choices=['host','guest']);p.add_argument('--port',type=int,default=27040);a=p.parse_args()
try:
    with socket.create_connection(('127.0.0.1',a.port),timeout=4) as s, s.makefile('rwb') as f:
        def cmd(line):
            f.write((line+'\n').encode());f.flush();r=f.readline().decode().strip()
            if not r or r.startswith('ERR'):raise RuntimeError(r or 'Disconnected')
            return r
        _,_,self_id,host_id=cmd('JOIN Demo'+a.role).split()
        if a.role=='host' and self_id!=host_id:raise RuntimeError('Start demo host first on an empty test server')
        i=0
        while True:
            if a.role=='host':
                for line in ['WBEGIN',f'WMETA {12000+i} rain',f'WENTITY 10 npc marsh clear_sky {i%100} 2 3 1','WENTITY 11 mutant marsh none 7 8 9 1','WSQUAD 3 clear_sky marsh base','WFACTION clear_sky 15','WCOMMIT']:cmd(line)
            print(cmd('WORLD'),flush=True);i+=1;time.sleep(1)
except KeyboardInterrupt:pass
