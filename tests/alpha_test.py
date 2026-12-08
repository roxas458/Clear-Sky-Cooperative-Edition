"""Launcher regression tests with synthetic PE headers (not actual Windows binaries)."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import tempfile
import socket

spec=importlib.util.spec_from_file_location('alpha',Path(__file__).resolve().parents[1]/'tools'/'alpha.py')
a=importlib.util.module_from_spec(spec);spec.loader.exec_module(a)

def invalid(fn):
    try: fn()
    except (ValueError,OSError): return
    raise AssertionError('Expected refusal')

def pe(path,machine=0x8664,marker=b''):
    header=bytearray(154);header[:2]=b'MZ';struct.pack_into('<I',header,60,128);header[128:132]=b'PE\0\0';struct.pack_into('<H',header,132,machine);struct.pack_into('<H',header,148,2);struct.pack_into('<H',header,152,0x20b)
    path.write_bytes(header+marker)

with tempfile.TemporaryDirectory() as td:
    root=Path(td).resolve();game=root/'test game';bin=game/'bin';bin.mkdir(parents=True);rel=root/'build'/'Release';rel.mkdir(parents=True)
    (game/'fsgame.ltx').touch();pe(bin/'xrEngine.exe');pe(bin/'xrGame.dll');pe(rel/'csce_bridge.dll');pe(rel/'csce_server.exe')
    path=root/'alpha.json';data=dict(game_dir='test game',game_exe='test game/bin/xrEngine.exe',build_dir='build',server_ip='127.0.0.1',bind_ip='127.0.0.1',port=27040,host_name='Host',guest_name='Guest',game_args=[])
    def cfg(**changes):
        path.write_text(json.dumps({**data,**changes}));return a.read_config(path)
    c=cfg();assert c['game']==game
    for changes in [dict(port=True),dict(port=65536),dict(host_name='Guest'),dict(guest_name='bad name'),dict(bind_ip='0.0.0.0'),dict(server_ip='8.8.8.8'),dict(game_args='-foo')]: invalid(lambda:cfg(**changes))
    invalid(lambda:a.game_check(c,bridge=True));a.deploy(c);a.deploy(c);assert a.game_check(c,bridge=True)==bin/'xrEngine.exe'
    pe(bin/'csce_bridge.dll',marker=b'other');invalid(lambda:a.deploy(c));invalid(lambda:a.game_check(c,bridge=True));assert (bin/'csce_bridge.dll').read_bytes().endswith(b'other')
    pe(bin/'xrGame.dll',machine=0x14c);invalid(lambda:a.game_check(c));pe(bin/'xrGame.dll')
    env=a.game_env(c,'guest',base={'PATH':'abc','cst_model_0':'old','CST_IP':'old','CST_NPC_VISUALS':'1'})
    assert env['PATH']=='abc' and env['CST_IP']=='127.0.0.1' and env['CST_NAME']=='Guest' and env['CST_ALIFE_CAPTURE']=='0' and env['CST_NPC_VISUALS']=='0' and 'cst_model_0' not in env
    assert a.game_env(c,'host',True,{})['CST_VISUALS']=='1' and a.game_env(c,'host',base={})['CST_ALIFE_CAPTURE']=='1'
    with socket.socket() as s:
        s.bind(('127.0.0.1',0));s.listen(1);a.probe(dict(c,port=s.getsockname()[1]))
    log=root/'game.log';log.write_text('other\n'+''.join(f'[CSCE] {i}\n' for i in range(90)))
    out=io.StringIO()
    with contextlib.redirect_stdout(out): assert a.log_report(log)==80
    assert out.getvalue().splitlines()[0]=='[CSCE] 10'
print('PASS: alpha configuration, PE checks, non-overwriting deploy, clean environment, TCP probe, log filter')
