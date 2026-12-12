"""Atomic position/snapshot commands must retain legacy validation and map lifecycle."""
from server_banner import check_banner
import socket,subprocess,sys
from contextlib import ExitStack
with socket.socket() as reserve:
    reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
proc=subprocess.Popen([sys.argv[1],"127.0.0.1",str(port),"Host"],stdout=subprocess.PIPE,text=True)
try:
    check_banner(proc)
    with ExitStack() as stack:
        def conn():
            sock=stack.enter_context(socket.create_connection(("127.0.0.1",port),timeout=4))
            f=stack.enter_context(sock.makefile("rwb"))
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            return cmd
        host=conn();guest=conn()
        assert host("POSESTATE marsh 1 2 3 0 2 0")=="ERR expected_JOIN_name"
        assert host("JOIN Host").startswith("OK JOIN ")
        assert guest("JOIN Guest").startswith("OK JOIN ")
        assert host("POSE marsh 1 2 3 0 2 0")=="OK POSE"
        s=guest("POSESTATE marsh 4 5 6 1 3 1")
        assert s.startswith("STATE ") and "Host marsh 1 2 3 0 2 0" in s and "Guest marsh 4 5 6 1 3 1" in s
        assert host("STATE2")==s
        assert guest("POSESTATE marsh 7 8 9 0 9 1")=="ERR invalid_pose"
        assert guest("POSSTATE marsh nan 0 0")=="ERR invalid_position"
        assert host("STATE2")==s
        s=guest("POSSTATE cordon 7 8 9")
        assert "Guest cordon 7 8 9 0 0 0" in s and "Guest marsh" not in s
        assert guest("HIDE")=="OK HIDE"
        assert "Guest cordon" not in host("STATE2")
        assert "Guest marsh 0 0 0 0 0 0" in guest("POSSTATE marsh 0 0 0")
        assert guest("POS marsh 2 3 4")=="OK POS"
        assert "Guest marsh 2 3 4" in host("STATE")
    print("PASS: atomic pose/state, validation, legacy protocol, map lifecycle and hide")
finally:
    proc.terminate();proc.wait(timeout=5)
