"""Local alpha setup and diagnostics. Python 3.9+, no third-party modules."""
import argparse
import ipaddress
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TOKEN = re.compile(r'[A-Za-z0-9_-]{1,48}\Z')


def need(path):
    if not path.is_file():
        raise ValueError(f'File not found: {path}')
    return path


def pe_x64(path):
    """Check PE signature, machine and PE32+ optional header. Not a trust check."""
    with need(path).open('rb') as f:
        h = f.read(64)
        if len(h) != 64 or h[:2] != b'MZ':
            raise ValueError(f'Not a Windows PE binary: {path}')
        offset = struct.unpack_from('<I', h, 60)[0]
        if offset < 64 or offset > 1024*1024:
            raise ValueError(f'Invalid PE header: {path}')
        f.seek(offset)
        h = f.read(26)
        if (len(h) != 26 or h[:4] != b'PE\0\0' or
                struct.unpack_from('<H', h, 4)[0] != 0x8664 or
                struct.unpack_from('<H', h, 20)[0] < 2 or
                struct.unpack_from('<H', h, 24)[0] != 0x20b):
            raise ValueError(f'Expected Windows x64 PE32+: {path}')
    return path


def read_config(path):
    path = path.resolve()
    c = json.loads(need(path).read_text(encoding='utf-8-sig'))
    if not isinstance(c, dict):
        raise ValueError('Config must be a JSON object')
    def text(key):
        x = c.get(key)
        if not isinstance(x, str) or not x.strip():
            raise ValueError(f'Invalid config field: {key}')
        return x
    def local(key):
        return (path.parent / text(key)).resolve()
    ip = ipaddress.IPv4Address(text('server_ip'))
    bind = ipaddress.IPv4Address(text('bind_ip'))
    # Alpha has no authentication. Restrict addresses to loopback or RFC1918 LAN.
    allowed = [ipaddress.IPv4Network(x) for x in ('127.0.0.0/8','10.0.0.0/8','172.16.0.0/12','192.168.0.0/16')]
    if not all(any(x in net for net in allowed) for x in (ip, bind)):
        raise ValueError('Use loopback or a specific private LAN IPv4 address (no public/wildcard binding)')
    port = c.get('port')
    if type(port) is not int or not 1 <= port <= 65535:
        raise ValueError('port must be an integer from 1 to 65535')
    host, guest = text('host_name'), text('guest_name')
    if not TOKEN.fullmatch(host) or not TOKEN.fullmatch(guest) or host == guest:
        raise ValueError('Names must be different and contain 1-48 ASCII letters/digits/_/-')
    args = c.get('game_args', [])
    if not isinstance(args, list) or not all(isinstance(a, str) and '\0' not in a for a in args):
        raise ValueError('game_args must be a list of strings')
    return dict(ip=str(ip), bind=str(bind), port=port, host=host, guest=guest,
                game=local('game_dir'), exe=local('game_exe'), build=local('build_dir'), args=args)


def binaries(c):
    return c['build']/'Release'/'csce_server.exe', c['build']/'Release'/'csce_bridge.dll'


def game_check(c, bridge=False):
    need(c['game']/'fsgame.ltx')
    exe = pe_x64(c['exe'])
    if c['game'] not in exe.parents:
        raise ValueError('game_exe must be inside the test game directory')
    pe_x64(exe.parent/'xrGame.dll')
    if bridge:
        pe_x64(exe.parent/'csce_bridge.dll')
        if (exe.parent/'csce_bridge.dll').read_bytes() != pe_x64(binaries(c)[1]).read_bytes():
            raise ValueError('Installed bridge differs from this build; check deploy instructions')
    return exe


def deploy(c):
    exe = game_check(c)
    source = pe_x64(binaries(c)[1])
    dest = exe.parent/'csce_bridge.dll'
    data = source.read_bytes()
    if dest.exists():
        if dest.read_bytes() != data:
            raise ValueError(f'Different DLL already exists: {dest}. Back it up manually first.')
        print('Bridge already installed (identical).')
        return
    # Exclusive creation prevents accidental replacement.
    with dest.open('xb') as f:
        f.write(data)
    print(f'Installed {dest}. xrGame.dll was NOT modified.')


def game_env(c, role, visuals=False, base=None):
    env = dict(os.environ if base is None else base)
    # Strip inherited CST settings (including experimental asset overrides).
    env = {k:v for k,v in env.items() if not k.upper().startswith('CST_')}
    env.update(CST_IP=c['ip'], CST_PORT=str(c['port']),
               CST_NAME=c[role], CST_ALIFE_CAPTURE='1' if role=='host' else '0',
               CST_WORLD_DIAGNOSTICS='1', CST_VISUALS='1' if visuals else '0',
               CST_NPC_VISUALS='0', CST_ANIMATIONS='0', CST_LABELS='0')
    return env


def probe(c):
    with socket.create_connection((c['ip'], c['port']), timeout=2):
        pass
    print('TCP reachable. This does not verify game integration or protocol compatibility.')


def build(c):
    if os.name != 'nt':
        raise ValueError('Windows build command requires Windows and Visual Studio 2022')
    if not shutil.which('cmake') or not shutil.which('ctest'):
        raise ValueError('Install CMake and add it to PATH')
    b = str(c['build'])
    for cmd in [['cmake','-S',str(ROOT),'-B',b,'-G','Visual Studio 17 2022','-A','x64'],
                ['cmake','--build',b,'--config','Debug'],
                [sys.executable,str(ROOT/'tests'/'run_all.py'),b],
                ['cmake','--build',b,'--config','Release']]:
        subprocess.run(cmd, check=True)
    for path in binaries(c):
        pe_x64(path)
    print('Standalone Windows x64 build ready; OpenXRay must still be built separately.')


def log_report(path):
    matches=[]
    with need(path).open('r',encoding='utf-8',errors='replace') as f:
        for line in f:
            if '[CSCE]' in line or '[CST]' in line:
                matches.append(line.rstrip())
                if len(matches)>80:
                    matches.pop(0)
    print('\n'.join(matches) if matches else 'No [CSCE] lines found. Check the log, enter a level and verify the patched engine.')
    return len(matches)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--config',type=Path,default=ROOT/'alpha_config.json')
    sub=p.add_subparsers(dest='command',required=True)
    for command in ('build','check','deploy','server','probe'):
        sub.add_parser(command)
    q=sub.add_parser('launch'); q.add_argument('role',choices=['host','guest']); q.add_argument('--visuals',action='store_true')
    q=sub.add_parser('log'); q.add_argument('path',type=Path)
    a=p.parse_args()
    if a.command=='log':
        log_report(a.path); return 0
    c=read_config(a.config)
    if a.command=='build': build(c)
    elif a.command=='check':
        game_check(c,bridge=True); pe_x64(binaries(c)[0]); print('Files and x64 headers OK. Patched engine compilation and in-game operation are NOT verified.')
    elif a.command=='deploy': deploy(c)
    elif a.command=='probe': probe(c)
    elif a.command=='server':
        if os.name!='nt': raise ValueError('Windows server executable required')
        return subprocess.call([str(pe_x64(binaries(c)[0])),c['bind'],str(c['port']),c['host']])
    elif a.command=='launch':
        if os.name!='nt': raise ValueError('Windows game launch required')
        exe=game_check(c,bridge=True); probe(c)
        return subprocess.call([str(exe),*c['args']],cwd=c['game'],env=game_env(c,a.role,a.visuals))
    return 0


if __name__=='__main__':
    try:
        sys.exit(main())
    except (ValueError,OSError,subprocess.CalledProcessError) as e:
        print(f'CST error: {e}',file=sys.stderr); sys.exit(1)
