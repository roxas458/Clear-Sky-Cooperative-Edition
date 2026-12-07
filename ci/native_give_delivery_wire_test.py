"""Named-campaign delivery protocol with simulated native inventory reports over TCP."""
import socket
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path

from server_ready import wait_ready

SERVER = str(Path(sys.argv[1]).resolve())


@contextmanager
def server(directory):
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    proc = subprocess.Popen(
        [SERVER, "127.0.0.1", str(port), "Host", "--campaign", "give_test", "4"],
        cwd=directory, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    try:
        wait_ready(proc, port)
        yield port
    finally:
        if proc.poll() is None:
            proc.kill()
        proc.wait(timeout=5)


@contextmanager
def player(port, name, incarnation):
    with socket.create_connection(("127.0.0.1", port), timeout=5) as conn, conn.makefile("rwb") as stream:
        def cmd(line):
            stream.write((line + "\n").encode("ascii"))
            stream.flush()
            return stream.readline().decode("ascii").strip()

        reply = cmd("JOIN " + name).split()
        assert reply[:2] == ["OK", "JOIN"], reply
        who = int(reply[2])
        assert cmd(f"POSEACTOR2 marsh 0 0 0 0 1 0 csky 1 0 {incarnation}").startswith("STATE ")
        rows = (row.split() for row in cmd("ACTORLIFE").split("|")[1:])
        row = next(row for row in rows if int(row[0]) == who)
        yield cmd, who, int(row[1]), int(row[2])


def bag(cmd, inc, items):
    scan = f"{len(items)} 1 {len(items)} " + " ".join(items)
    assert cmd(f"NATIVEINVPUT 0 {inc} marsh {scan} E 65535 65535") == "OK NATIVEINV"


source = ["3 bandage 750 3 0"]
target = ["7 bandage 750 3 0"]
bits = 1061158912  # IEEE 754 binary32 encoding of 0.75
with tempfile.TemporaryDirectory() as campaign:
    with server(campaign) as port, player(port, "Host", 1) as host, player(port, "Guest", 2) as guest:
        h, hid, hs, hb = host
        g, gid, gs, gb = guest
        bag(h, 1, source)
        bag(g, 2, [])
        offer = f"NATIVEGIVESELECT2 {gid} {gb} 0 marsh 3 bandage 750 3 0 1 bandage_003 {bits} 1"
        assert h(offer) == "ERR native_give_clients_not_ready"
        assert h("NATIVEGIVEWORK 0 1 0 0 0") == g("NATIVEGIVEWORK 0 2 0 0 0") == "NATIVEGIVEIDLE"
        assert h(offer.replace(str(bits), "0")) == "ERR native_give_request"
        assert " offered bandage 750" in h(offer)
        decide = f"NATIVEGIVEDECIDE {hid} {hb} 1 accept"
        assert h(decide) == "ERR native_give_recipient"
        queued = g(decide)
        assert " queued bandage 750" in queued and g(decide) == queued
        debit = h("NATIVEGIVEWORK 0 1 0 0 0").split()
        assert debit[:4] == ["NATIVEGIVEWORK", "1", "0", "1"]
        scope = int(debit[4])
        assert debit[5:] == [str(hs), "1", "debit", "3", "bandage", "bandage_003", str(bits)]
        assert g("NATIVEGIVEWORK 0 2 0 0 0") == "NATIVEGIVEWAIT"
        assert h(f"NATIVEGIVEWORK 0 1 {scope} {hs} 1").split() == debit
        receipt = f"NATIVEGIVERECEIPT 0 1 {scope} {hs} 1 3 bandage_003"
        assert h(receipt) == "ERR native_give_stale_inventory"
        bag(h, 1, source)
        assert h(receipt) == "ERR native_give_debit_evidence"
        assert g(f"NATIVEGIVEWORK 0 2 {scope} {hs} 1") == "ERR native_give_identity"
        assert g(f"NATIVEGIVEWORK 0 2 {scope} {gs} 1") == "NATIVEGIVEWAIT"
        bag(h, 1, [])
        assert h(receipt) == h(receipt) == "OK NATIVEGIVERECEIPT"
        assert " credit " in g(f"NATIVEGIVEWORK 0 2 {scope} {gs} 0")
        assert " queued " in h(decide.replace("accept", "status"))
    # Kill the actual server between debit and credit. Both TCP connections,
    # actor incarnations and registry bindings are newly created on restart.
    with server(campaign) as port, player(port, "Host", 9) as host, player(port, "Guest", 8) as guest:
        h, _, new_hs, _ = host
        g, _, new_gs, _ = guest
        assert (new_hs, new_gs) == (hs, gs)
        bag(h, 9, [])
        bag(g, 8, [])
        assert h(f"NATIVEGIVEWORK 0 9 {scope} {hs} 1") == "NATIVEGIVEIDLE"
        marker = f"cst_give_{scope}_1"
        receipt = f"NATIVEGIVERECEIPT 0 8 {scope} {gs} 1 7 {marker}"
        assert g(receipt) == "ERR native_give_unissued"
        assert " credit " in g(f"NATIVEGIVEWORK 0 8 {scope} {gs} 1")
        assert g(receipt) == "ERR native_give_stale_inventory"
        bag(g, 8, [])
        assert g(receipt) == "ERR native_give_credit_evidence"
        bag(g, 8, target)
        assert g(receipt.replace(marker, "wrong_name")) == "ERR native_give_credit_evidence"
        assert g(receipt) == g(receipt) == "OK NATIVEGIVERECEIPT"
        assert g(f"NATIVEGIVEWORK 0 8 {scope} {gs} 1") == "NATIVEGIVEIDLE"
        # Earlier local saves can replay their own side of completed transfers.
        assert " debit " in h("NATIVEGIVEWORK 0 9 0 0 0")
        assert " credit " in g("NATIVEGIVEWORK 0 8 0 0 0")
    with server(campaign) as port, player(port, "Guest", 11) as guest:
        g, _, _, _ = guest
        assert g(f"NATIVEGIVEWORK 0 11 {scope} {gs} 1") == "NATIVEGIVEIDLE"
# Direct delivery requires no recipient decision and preserves the debit-before-
# credit ordering, replay protection, and the same campaign journal.
with tempfile.TemporaryDirectory() as campaign:
    with server(campaign) as port, player(port, "Host", 1) as host, player(port, "Guest", 2) as guest:
        h, hid, hs, hb = host
        g, gid, gs, gb = guest
        bag(h, 1, source)
        bag(g, 2, [])
        direct = f"NATIVEGIVESELECT3 {gid} {gb} 0 marsh 3 bandage 750 3 0 1 bandage_003 {bits} 1"
        assert h(direct) == "ERR native_give_clients_not_ready"
        assert h("NATIVEGIVEWORK 0 1 0 0 0") == g("NATIVEGIVEWORK 0 2 0 0 0") == "NATIVEGIVEIDLE"
        queued = h(direct)
        assert " queued bandage 750" in queued, queued
        assert h(direct) == queued
        assert h(direct.replace("NATIVEGIVESELECT3", "NATIVEGIVESELECT2")) == "ERR native_give_nonce_conflict"
        assert " queued " in g("NATIVEGIVEINBOX")
        debit = h("NATIVEGIVEWORK 0 1 0 0 0").split()
        scope = int(debit[4])
        assert debit[5:] == [str(hs), "1", "debit", "3", "bandage", "bandage_003", str(bits)]
        assert g("NATIVEGIVEWORK 0 2 0 0 0") == "NATIVEGIVEWAIT"
        receipt = f"NATIVEGIVERECEIPT 0 1 {scope} {hs} 1 3 bandage_003"
        assert h(receipt) == "ERR native_give_stale_inventory"
        bag(h, 1, source)
        assert h(receipt) == "ERR native_give_debit_evidence"
        bag(h, 1, [])
        assert h(receipt) == "OK NATIVEGIVERECEIPT"
        assert " credit " in g(f"NATIVEGIVEWORK 0 2 {scope} {gs} 0")
        bag(g, 2, target)
        assert g(f"NATIVEGIVERECEIPT 0 2 {scope} {gs} 1 7 cst_give_{scope}_1") == "OK NATIVEGIVERECEIPT"
        assert " delivered " in h("NATIVEGIVEINBOX")
print("PASS native supply delivery protocol, direct delivery, repeated receipts and two campaign restarts")
