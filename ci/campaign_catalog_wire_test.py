"""Manual CI regression for the real server, using synthetic checkpoints."""
from release_package import VERSION
from server_ready import wait_ready
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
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
    data=struct.pack("<III",0xffffffff,7,128)+b"A"*8192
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
            import time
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
            assert h("PREGET "+ht[1]+" 1 0")=="BOOTDATA 0 "+data.hex()
            assert g("PREGET "+gt[1]+" 1 0")=="BOOTDATA 0 "+data.hex()
            assert g("PREABORT").startswith("PRELOBBY ")
            assert g("PREGET "+gt[1]+" 1 0")=="ERR campaign_chunk"
    with server("story_b") as p:
        with peer(p) as h:
            assert join(h,"Host")=="CAMPAIGNPLAYER 1 1"
            assert h("CHECKPOINT META")=="ERR no_checkpoint"
    with server() as p:
        with peer(p) as h:
            assert join(h,"Host")=="ERR no_campaign"
            assert h("CAMPAIGNINFO")=="ERR no_campaign"
    a=root/"cst_campaigns"/"campaign_story_a"
    b=root/"cst_campaigns"/"campaign_story_b"
    assert (a/"campaign.cst").is_file() and (a/"checkpoint.cst").is_file()
    assert (b/"campaign.cst").is_file() and not (b/"checkpoint.cst").exists()
    raw=bytearray((a/"campaign.cst").read_bytes());raw[-1]^=1
    (a/"campaign.cst").write_bytes(raw)
    corrupt=subprocess.run([exe,"127.0.0.1",str(port()),"Host","--campaign","story_a","2"],
        cwd=root,capture_output=True,text=True,timeout=5)
    assert corrupt.returncode!=0 and "checksum" in corrupt.stderr.lower()
print("PASS named campaign isolation, restart, identity, capacity, checkpoint recovery and corruption rejection")
