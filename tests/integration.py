from server_banner import check_banner
import socket, subprocess, sys, time
from contextlib import ExitStack

with socket.socket() as reserve:
    reserve.bind(('127.0.0.1', 0))
    port = reserve.getsockname()[1]
server = subprocess.Popen([sys.argv[1], '127.0.0.1', str(port)], stdout=subprocess.PIPE, text=True)
try:
    check_banner(server)
    with ExitStack() as stack:
        def connect():
            sock = stack.enter_context(socket.create_connection(('127.0.0.1',port), timeout=3))
            return sock, stack.enter_context(sock.makefile('rwb'))
        def cmd(f, line):
            f.write((line+'\n').encode()); f.flush()
            return f.readline().decode().strip()
        a, af = connect(); b,bf = connect()
        assert cmd(af,'STATE') == 'ERR expected_JOIN_name'
        assert cmd(af,'JOIN Scar') == 'OK JOIN 1 1'
        assert cmd(bf,'JOIN Scar') == 'ERR duplicate_name'
        assert cmd(bf,'JOIN Friend') == 'OK JOIN 2 1'
        assert cmd(af,'POS marsh 10 2 30') == 'OK POS'
        assert cmd(bf,'POS cordon 4 5 6') == 'OK POS'
        state=cmd(bf,'STATE'); assert 'P 1 Scar marsh 10 2 30' in state and 'P 2 Friend cordon 4 5 6' in state
        assert cmd(bf,'FLAG intro_done 1') == 'ERR host_only'
        assert cmd(af,'FLAG intro_done 1') == 'OK FLAG'
        assert 'F intro_done 1' in cmd(bf,'STATE')
        assert cmd(bf,'POS marsh nan 0 0') == 'ERR invalid_position'
        c,cf=connect(); d,df=connect()
        assert cmd(cf,'JOIN Third') == 'OK JOIN 3 1'
        assert cmd(df,'JOIN Fourth') == 'OK JOIN 4 1'
        e,ef=connect(); e.sendall(b'JOIN Overflow\n'); assert ef.readline().decode().strip() == 'ERR full'
        af.close(); a.close()
        for _ in range(50):
            state=cmd(bf,'STATE')
            if state.startswith('STATE 2 |') and 'P 1 Scar' not in state: break
            time.sleep(.02)
        else: raise AssertionError('Host migration failed')
        assert cmd(bf,'FLAG intro_done 0') == 'OK FLAG'
    server.terminate(); server.wait(timeout=5)
    logs=server.stdout.read()
    assert "[JOIN] Scar id=1 players=1/4 host=1" in logs
    assert "[JOIN] Friend id=2 players=2/4 host=1" in logs
    assert "[MAP] Scar -> marsh" in logs
    assert "[LEAVE] Scar id=1 players=3/4 host=2" in logs
    print('PASS: join, validation, duplicate name, player synchronization, flags, host permissions, capacity, disconnect, host migration')
finally:
    server.terminate(); server.wait(timeout=5)
