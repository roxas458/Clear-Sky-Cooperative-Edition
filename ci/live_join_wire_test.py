"""Loopback regression: late admission must not interrupt the host."""
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager
from server_ready import wait_ready

exe=pathlib.Path(sys.argv[1]).resolve()

@contextmanager
def peer(port):
    with socket.create_connection(("127.0.0.1",port),timeout=5) as sock:
        with sock.makefile("rwb") as stream:
            def cmd(line):
                time.sleep(.11)
                stream.write((line+"\n").encode("ascii"));stream.flush()
                return stream.readline().decode("ascii").strip()
            yield cmd

def publish(h,data):
    assert h("CHECKPOINT START "+str(len(data)))=="OK START"
    assert h("CHECKPOINT PUT 0 "+data.hex())=="OK PUT"
    assert h("CHECKPOINT COMMIT")=="OK COMMIT"

def host_loaded(h):
    # PRELIVE requires a fresh native actor binding, not merely a legacy pose.
    reply=h("POSEACTOR2 marsh 0 0 0 0 1 0 csky 1 0 1")
    assert reply.startswith("STATE "),reply
    life=h("ACTORLIFE")
    assert life.startswith("ACTORLIFE 1 1 | ") and life.endswith(" marsh loaded"),life

def prepare(g,name,h):
    # The real game sends poses continuously. Refresh immediately before
    # admission and expose the authoritative server/actor state on failure.
    host_loaded(h)
    view=g("PRELIVE "+name)
    assert view.startswith("PRELOBBY 1 "),(view,h("ACTORLIFE"),h("CHECKPOINT META"),g("SERVERINFO"))
    for op in ("PREENTER","PRECOMMIT"):
        view=g(op+" "+view.split()[2])
        assert view.startswith("PRELOBBY 1 "),view
    ticket=g("PRETICKET "+view.split()[2])
    assert ticket.startswith("TICKET1 "),ticket
    return ticket.split()[1]

with tempfile.TemporaryDirectory() as td:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
    process=subprocess.Popen([str(exe),"127.0.0.1",str(port),"Host","--campaign","live_join_test","3"],
                             cwd=td,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        wait_ready(process,port)
        with peer(port) as h,peer(port) as g,peer(port) as other:
            assert h("JOIN Host").startswith("OK JOIN ")
            assert g("PRELIVE Guest")=="ERR live_unavailable"
            assert h("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert g("PRELIVE Guest")=="ERR live_unavailable"
            data=struct.pack("<III",0xffffffff,7,128)+b"first checkpoint"
            publish(h,data)
            # A checkpoint and legacy pose alone must not grant live admission.
            assert g("PRELIVE Guest")=="ERR live_unavailable"
            host_loaded(h)
            assert g("PREJOIN Guest")=="ERR pre_unavailable"
            assert g("PRELIVE host")=="ERR pre_name"
            ticket=prepare(g,"Guest",h)
            assert other("PRELIVE Other")=="ERR live_busy"
            assert other("JOIN Other")=="ERR handoff_reserved"
            assert g("PREPLAN "+ticket).startswith(f"BOOT1 live_join_test 1 {len(data)} ")
            assert g("PREGET "+ticket+" 1 0")=="BOOTDATA 0 "+data.hex()
            with peer(port) as premature:
                assert premature("HANDOFF Guest "+ticket)=="OK HANDOFF"
                assert premature("JOIN Guest")=="ERR handoff_invalid"
            # Changed checkpoint invalidates the first reservation, even
            # before the worker is prepared. The host remains connected.
            host_loaded(h)
            publish(h,data+b" updated")
            assert g("PREPLAN "+ticket)=="ERR live_changed"
            assert g("PREABORT").startswith("PRELOBBY ")
            assert h("CAMPAIGNPLAYER")=="CAMPAIGNPLAYER 1 1"
        with peer(port) as h,peer(port) as g:
            assert h("JOIN Host").startswith("OK JOIN ")
            host_loaded(h)
            ticket=prepare(g,"Guest",h)
            assert g("PREGET "+ticket+" 2 0")=="BOOTDATA 0 "+(data+b" updated").hex()
            assert g("PRESEAL "+ticket)=="OK SEAL"
            with peer(port) as game:
                assert game("HANDOFF Guest "+ticket)=="OK HANDOFF"
                assert game("JOIN Guest").startswith("OK JOIN ")
                assert h("CAMPAIGNPLAYER")=="CAMPAIGNPLAYER 1 1"
                assert game("CHECKPOINT META")==f"SAVE 2 {len(data+b' updated')}"
                # An already-connected name can be rejected by an earlier
                # duplicate-player guard. That alone does not prove ticket use.
                roster=h("CAMPAIGNROSTER")
                assert roster.startswith("CAMPAIGNROSTER 1 2 "),roster
                with peer(port) as replay:
                    assert replay("HANDOFF Guest "+ticket)=="OK HANDOFF"
                    reply=replay("JOIN Guest")
                    assert reply.startswith("ERR "),reply
                    assert h("CAMPAIGNROSTER")==roster
            # Remove the duplicate-name condition and check the consumed
            # ticket itself. Do not allow arbitrary rejection here.
            deadline=time.monotonic()+5
            while True:
                roster=h("CAMPAIGNROSTER")
                if roster.startswith("CAMPAIGNROSTER 1 1 "):break
                assert time.monotonic()<deadline,roster
                time.sleep(.05)
            host_loaded(h)
            with peer(port) as replay:
                assert replay("HANDOFF Guest "+ticket)=="OK HANDOFF"
                reply=replay("JOIN Guest")
                assert reply=="ERR handoff_invalid",reply
            assert h("CAMPAIGNROSTER")==roster
            # A genuinely new reservation still works for the disconnected
            # participant, proving that the consumed token was the rejection.
            with peer(port) as fresh:
                host_loaded(h)
                fresh_ticket=prepare(fresh,"Guest",h)
                assert fresh_ticket!=ticket
                assert fresh("PRESEAL "+fresh_ticket)=="OK SEAL"
                with peer(port) as rejoined:
                    assert rejoined("HANDOFF Guest "+fresh_ticket)=="OK HANDOFF"
                    reply=rejoined("JOIN Guest")
                    assert reply.startswith("OK JOIN "),reply
                    assert h("CAMPAIGNROSTER").startswith("CAMPAIGNROSTER 1 2 ")
    finally:
        if process.poll() is None:process.kill()
        process.wait(timeout=5)
print("PASS active campaign admission, checkpoint transfer, revision guard and single-use ticket")
