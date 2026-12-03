"""Manual CI regression for the real server, using synthetic checkpoints."""
from release_package import VERSION
from server_ready import wait_ready
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager

exe = str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as td:
    root = pathlib.Path(td)
    def port():
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            return s.getsockname()[1]
    @contextmanager
    def server(campaign=None, slots="2"):
        p=port()
        args=[exe,"127.0.0.1",str(p),"Host"]
        if campaign is not None:args += ["--campaign",campaign,slots]
        proc=subprocess.Popen(args,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            wait_ready(proc, p)
            yield p
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait(timeout=5)
    @contextmanager
    def peer(p):
        with socket.create_connection(("127.0.0.1",p),timeout=5) as s,s.makefile("rwb") as f:
            def cmd(line):
                f.write((line+"\n").encode());f.flush();return f.readline().decode().strip()
            yield cmd
    def join(c,name):
        assert c("JOIN "+name).startswith("OK JOIN ")
        return c("CAMPAIGNPLAYER")
    # Exercise two full pre-game chunks and a short final chunk, not just a
    # tiny save that fits into a single server reply.
    transfer_chunk=65536
    data=struct.pack("<III",0xffffffff,7,128)+(bytes(range(256))*513)[:2*transfer_chunk+37-12]
    assert len(data)==2*transfer_chunk+37
    with server("story_a") as p:
        with peer(p) as h,peer(p) as g,peer(p) as duplicate,peer(p) as full:
            assert join(h,"Host")=="CAMPAIGNPLAYER 1 1"
            assert h("WORLDBACKEND")=="WORLDBACKEND 1 host_relay native_probe_available remote_actor_backend_unavailable"
            assert h("CAMPAIGNINFO")=="CAMPAIGNINFO 1 story_a Host awaiting_world 1 2 1 0 ok"
            assert duplicate("JOIN host")=="ERR campaign_owner_case"
            assert join(g,"Guest")=="CAMPAIGNPLAYER 1 2"
            assert full("JOIN Other")=="ERR campaign_full"
            assert h("POSEPROFILE marsh 0 0 0 0 0 0 csky 1").startswith("STATE ")
            assert "host_relay" in h("CAMPAIGNINFO")
            assert h("CHECKPOINT START "+str(len(data)))=="OK START"
            for i in range(0,len(data),4096):
                time.sleep(.11)
                assert h(f"CHECKPOINT PUT {i} "+data[i:i+4096].hex())=="OK PUT"
            assert h("CHECKPOINT COMMIT")=="OK COMMIT"
            assert g("CAMPAIGNINFO").split()[-2]=="1"
            assert g("CAMPAIGNROSTER").startswith("CAMPAIGNROSTER 1 2 ")
    with server("story_a") as p:
        with peer(p) as g,peer(p) as duplicate,peer(p) as h:
            assert join(g,"Guest")=="CAMPAIGNPLAYER 1 2"
            assert "awaiting_host" in g("CAMPAIGNINFO")
            assert duplicate("JOIN guest")=="ERR campaign_name_in_use"
            assert join(h,"Host")=="CAMPAIGNPLAYER 1 1"
            assert h("CHECKPOINT META").startswith("SAVE 1 ")
    # Reopen the persisted campaign and verify the same immutable checkpoint
    # descriptor for both approved lobby participants before gameplay JOIN.
    with server("story_a") as p:
        with peer(p) as raw_h,peer(p) as raw_g:
            def paced(command):
                def send(line):
                    time.sleep(.11)
                    return command(line)
                return send
            h,g=paced(raw_h),paced(raw_g)
            def rev(c):return c("PREREAD").split()[2]
            assert h("PREJOIN Host").startswith("PRELOBBY ")
            assert g("PREJOIN Guest").startswith("PRELOBBY ")
            assert h("PREREADY "+rev(h)+" 1").startswith("PRELOBBY ")
            assert g("PREREADY "+rev(g)+" 1").startswith("PRELOBBY ")
            assert h("PRESTART "+rev(h)).startswith("PRELOBBY ")
            for c in (h,g):
                assert c("PREENTER "+rev(c)).startswith("PRELOBBY ")
                assert c("PRECOMMIT "+rev(c)).startswith("PRELOBBY ")
            ht=h("PRETICKET "+rev(h)).split()
            gt=g("PRETICKET "+rev(g)).split()
            assert ht[0]==gt[0]=="TICKET1"
            checksum=14695981039346656037
            for byte in data:
                checksum=((checksum^byte)*1099511628211)&0xffffffffffffffff
            expected=f"BOOT1 story_a 1 {len(data)} {checksum}"
            assert h("PREPLAN "+ht[1])==expected
            assert g("PREPLAN "+gt[1])==expected
            assert g("PREPLAN "+ht[1])=="ERR campaign_plan"
            assert g("PREGET "+ht[1]+" 1 0")=="ERR campaign_chunk"
            assert h("PREGET "+ht[1]+" 2 0")=="ERR campaign_chunk"
            assert h("PREGET "+ht[1]+" 1 1")=="ERR campaign_chunk"
            for command,ticket in ((h,ht[1]),(g,gt[1])):
                received=bytearray()
                for offset in range(0,len(data),transfer_chunk):
                    reply=command(f"PREGET {ticket} 1 {offset}")
                    tag,position,encoded=reply.split()
                    assert tag=="BOOTDATA" and int(position)==offset
                    chunk=bytes.fromhex(encoded)
                    assert len(chunk)==min(transfer_chunk,len(data)-offset)
                    received.extend(chunk)
                assert received==data
                assert command(f"PREGET {ticket} 1 {3*transfer_chunk}")=="ERR campaign_chunk"
            assert g("PREABORT").startswith("PRELOBBY ")
            assert g("PREGET "+gt[1]+" 1 0")=="ERR campaign_chunk"
    with server("story_b") as p:
        with peer(p) as raw_h,peer(p) as raw_g,peer(p) as gameplay_h,peer(p) as gameplay_g:
            def pace(command):
                def send(line):
                    time.sleep(.11)
                    return command(line)
                return send
            h,g=pace(raw_h),pace(raw_g)
            def rev(c):return c("PREREAD").split()[2]
            assert h("PREJOIN Host").startswith("PRELOBBY ")
            assert g("PREJOIN Guest").startswith("PRELOBBY ")
            assert h("PREREADY "+rev(h)+" 1").startswith("PRELOBBY ")
            assert g("PREREADY "+rev(g)+" 1").startswith("PRELOBBY ")
            assert h("PRESTART "+rev(h)).startswith("PRELOBBY ")
            for c in (h,g):
                assert c("PREENTER "+rev(c)).startswith("PRELOBBY ")
                assert c("PRECOMMIT "+rev(c)).startswith("PRELOBBY ")
            ht=h("PRETICKET "+rev(h)).split()[1]
            gt=g("PRETICKET "+rev(g)).split()[1]
            assert h("PREWAIT "+ht)=="ERR first_start_wait"
            assert g("PREWAIT "+gt)=="OK WAIT"
            assert g("PRESEAL "+gt)=="ERR first_start_wait"
            assert g("PREPLAN "+gt)=="BOOT1 story_b 0 0 0"
            assert gameplay_h("HANDOFF Host "+ht)=="OK HANDOFF"
            assert gameplay_h("JOIN Host").startswith("OK JOIN ")
            assert gameplay_g("HANDOFF Guest "+gt)=="OK HANDOFF"
            assert gameplay_g("JOIN Guest")=="ERR handoff_invalid"
            first=struct.pack("<III",0xffffffff,7,128)+b"first checkpoint"
            assert gameplay_h("FIRSTCHECKPOINT START "+str(len(first)))=="OK START"
            assert gameplay_h("FIRSTCHECKPOINT PUT 0 "+first.hex())=="OK PUT"
            assert gameplay_h("FIRSTCHECKPOINT COMMIT")=="OK COMMIT"
            assert gameplay_h("FIRSTCHECKPOINT START "+str(len(first)))=="ERR first_checkpoint_exists"
            assert g("PREPLAN "+gt).startswith(f"BOOT1 story_b 1 {len(first)} ")
            assert g("PREGET "+gt+" 1 0")=="BOOTDATA 0 "+first.hex()
            assert g("PRESEAL "+gt)=="OK SEAL"
            assert gameplay_g("HANDOFF Guest "+gt)=="OK HANDOFF"
            assert gameplay_g("JOIN Guest").startswith("OK JOIN ")
            assert gameplay_g("CHECKPOINT META")==f"SAVE 1 {len(first)}"
            assert gameplay_g("FIRSTCHECKPOINT START "+str(len(first)))=="ERR host_only"
    with server() as p:
        with peer(p) as h:
            assert join(h,"Host")=="ERR no_campaign"
            assert h("CAMPAIGNINFO")=="ERR no_campaign"
    a=root/"cst_campaigns"/"campaign_story_a"
    b=root/"cst_campaigns"/"campaign_story_b"
    assert (a/"campaign.cst").is_file() and (a/"checkpoint.cst").is_file()
    assert (b/"campaign.cst").is_file() and (b/"checkpoint.cst").is_file()
    raw=bytearray((a/"campaign.cst").read_bytes());raw[-1]^=1
    (a/"campaign.cst").write_bytes(raw)
    corrupt=subprocess.run([exe,"127.0.0.1",str(port()),"Host","--campaign","story_a","2"],
        cwd=root,capture_output=True,text=True,timeout=5)
    assert corrupt.returncode!=0 and "checksum" in corrupt.stderr.lower()
print("PASS named campaign isolation, restart, identity, capacity, checkpoint recovery and corruption rejection")
