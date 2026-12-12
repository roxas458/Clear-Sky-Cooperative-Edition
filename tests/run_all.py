"""Run all standalone regression tests against an existing Debug build."""
import argparse, pathlib, subprocess, sys, os
p=argparse.ArgumentParser();p.add_argument('build',type=pathlib.Path);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]; build=a.build.resolve()
win=os.name=='nt'; folder=build/'Debug' if win and (build/'Debug').is_dir() else build
server=folder/('csce_server.exe' if win else 'csce_server'); lib=folder/('csce_bridge.dll' if win else 'libcsce_bridge.so')
if not server.is_file() or not lib.is_file():sys.exit('Build Debug server and bridge first')
subprocess.run(['ctest','--test-dir',str(build),'-C','Debug','--output-on-failure'],check=True)
for test,args in [('integration.py',[server]),('scope_reset_test.py',[server]),('session_recovery_test.py',[server,lib]),('bridge_test.py',[server,lib]),('pose_test.py',[server,lib]),('patch_test.py',[]),('world_test.py',[server,lib]),('authority_test.py',[server]),('alpha_test.py',[])]:
    subprocess.run([sys.executable,str(root/'tests'/test),*map(str,args)],check=True)
print('PASS: all standalone test suites (CTest + 9 Python)')
