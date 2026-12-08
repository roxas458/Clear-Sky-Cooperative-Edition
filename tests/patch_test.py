import pathlib, tempfile, subprocess, sys
script=pathlib.Path(__file__).resolve().parents[1]/'engine'/'apply.py'
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td); folder=root/'src'/'xrGame'; folder.mkdir(parents=True); f=folder/'Level.cpp'
    for nl in ('\n','\r\n'):
        original=nl.join(['extern CUISequencer* g_tutorial;','CLevel::~CLevel()','{','}','void CLevel::OnFrame()','{','    inherited::OnFrame();','}','void CLevel::OnRender()','{','    HUD().RenderUI();','}','']).encode(); f.write_bytes(original)
        def run(*args): return subprocess.run([sys.executable,str(script),str(root),*args],capture_output=True)
        assert run('--check').returncode==0 and f.read_bytes()==original and not (folder/'csce_engine_hook.hpp').exists()
        assert run().returncode==0
        assert b'csce_engine::frame(*this);' in f.read_bytes()
        assert b'csce_engine::render();' in f.read_bytes()
        assert (folder/'csce_actor_profile.hpp').is_file()
        assert (folder/'csce_world_adapter.hpp').is_file()
        assert (folder/'csce_npc_replica.hpp').is_file()
        assert b'CST_WORLD_DIAGNOSTICS' in (folder/'csce_engine_hook.hpp').read_bytes()
        assert run().returncode!=0
        assert run('--remove').returncode==0 and f.read_bytes()==original and not (folder/'csce_npc_replica.hpp').exists()
        f.write_bytes(b'changed source'); assert run().returncode!=0 and f.read_bytes()==b'changed source'
    print('PASS: patch apply, duplicate protection, removal, CRLF, changed-source refusal')
