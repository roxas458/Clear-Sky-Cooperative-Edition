"""Install or remove a small, reversible source-level hook. No engine downloads."""
import argparse, pathlib, shutil, sys, subprocess, hashlib
p=argparse.ArgumentParser(); p.add_argument('root',type=pathlib.Path); mode=p.add_mutually_exclusive_group(); mode.add_argument('--remove',action='store_true'); mode.add_argument('--check',action='store_true'); a=p.parse_args()
folder=a.root/'src'/'xrGame'; level=folder/'Level.cpp'; hook=folder/'csce_engine_hook.hpp'; backup=folder/'Level.cpp.cst-original'
source=pathlib.Path(__file__).with_name('csce_engine_hook.hpp')
profile=folder/'csce_actor_profile.hpp'; profile_source=source.with_name(profile.name)
adapter=folder/'csce_world_adapter.hpp'; adapter_source=source.with_name(adapter.name)
npc=folder/"csce_npc_replica.hpp"; npc_source=source.with_name(npc.name)
if not level.is_file(): sys.exit('OpenXRay src/xrGame/Level.cpp not found')
raw=level.read_bytes(); nl=b'\r\n' if b'\r\n' in raw else b'\n'
anchors=[(b'extern CUISequencer* g_tutorial;',b'#include "csce_engine_hook.hpp"'+nl+nl+b'extern CUISequencer* g_tutorial;'),(b'    inherited::OnFrame();',b'    inherited::OnFrame();'+nl+b'    csce_engine::frame(*this);'),(b'CLevel::~CLevel()'+nl+b'{',b'CLevel::~CLevel()'+nl+b'{'+nl+b'    csce_engine::shutdown();'),(b'    HUD().RenderUI();',b'    HUD().RenderUI();'+nl+b'    csce_engine::render();')]
if a.remove:
    if not backup.is_file() or not hook.is_file() or not profile.is_file() or not adapter.is_file() or not npc.is_file(): sys.exit('Missing backup or hook; no changes made')
    original=backup.read_bytes(); expected=original
    for old,new in anchors: expected=expected.replace(old,new,1)
    if raw!=expected or hook.read_bytes()!=source.read_bytes() or profile.read_bytes()!=profile_source.read_bytes() or adapter.read_bytes()!=adapter_source.read_bytes() or npc.read_bytes()!=npc_source.read_bytes(): sys.exit('Files changed since install; restore manually to preserve your edits')
    level.write_bytes(original); hook.unlink(); profile.unlink(); adapter.unlink(); npc.unlink(); backup.unlink(); print('Restored original Level.cpp'); sys.exit()
if backup.exists() or hook.exists() or profile.exists() or adapter.exists() or npc.exists() or b'csce_engine::' in raw: sys.exit('Hook or backup already exists; no changes made')
if any(raw.count(old)!=1 for old,_ in anchors): sys.exit('Source differs from expected OpenXRay dev; no changes made')
if a.check:
    try:
        revision=subprocess.check_output(['git','-C',str(a.root),'rev-parse','HEAD'],stderr=subprocess.DEVNULL,text=True).strip()
    except (OSError,subprocess.CalledProcessError): revision='unknown (no Git checkout)'
    print('OpenXRay commit:',revision)
    print('Level.cpp SHA256:',hashlib.sha256(raw).hexdigest())
    print('All four source anchors matched. Compilation compatibility is NOT verified.')
    sys.exit()
updated=raw
for old,new in anchors: updated=updated.replace(old,new,1)
backup.write_bytes(raw); shutil.copyfile(source,hook); shutil.copyfile(profile_source,profile); shutil.copyfile(adapter_source,adapter); shutil.copyfile(npc_source,npc); level.write_bytes(updated); print('Hook installed; build OpenXRay normally (Windows x64)')
