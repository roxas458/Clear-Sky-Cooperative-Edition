"""One-time owner-requested CSCE naming migration. No wire/save-format changes."""
import ast
import json
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
def git(*args):
    return subprocess.check_output(["git",*args],cwd=ROOT)
def tracked():
    return [Path(p.decode("utf-8")) for p in git("ls-files","-z").split(b"\0") if p]
def write(path,data):
    if path.read_bytes()!=data:
        path.write_bytes(data)
def active(p):
    return not (p.as_posix().startswith(("docs/migration/","docs/history/")) or
                p.as_posix() in ("ci/rebrand_csce.py",".github/workflows/rebrand-csce.yml"))
def text_file(p):
    return (p.suffix.lower() in {".cpp",".c",".h",".hpp",".inc",".inl",".py",".txt",".md",".yml",".yaml",".json",".cmd",".ps1",".cmake",".xml",".vcxproj",".filters",".ltx"} or p.name=="CMakeLists.txt") and active(p)
def replacement_pattern(mapping):
    return re.compile(rb"(?<![A-Za-z0-9_])(?:"+
        b"|".join(re.escape(k) for k in sorted(mapping,key=len,reverse=True))+rb")(?![A-Za-z0-9_])")
def rename_file(p):
    n=p.name
    if n.startswith("cst_") and p.suffix.lower() in {".cpp",".c",".h",".hpp",".inc",".inl",".py"}:
        return p.with_name("csce_"+n[4:])
    if p.as_posix().startswith(("ci/","ci-runtime/")):
        if n.startswith("CST_") and p.suffix.lower()==".txt":
            return p.with_name("CSCE_"+n[4:])
        if n=="VERIFY_CST.ps1":
            return p.with_name("VERIFY_CSCE.ps1")
    return p
def run():
    files=tracked()
    for p in files:
        if p.is_symlink() or not p.is_file():
            raise RuntimeError("Unexpected source entry "+str(p))
    changes={p:rename_file(p) for p in files if active(p) and rename_file(p)!=p}
    if len(changes)<200: raise RuntimeError("Unexpected rename scope")
    existing={p.as_posix().casefold() for p in files}
    new={p.as_posix().casefold() for p in changes.values()}
    if len(new)!=len(changes) or new&existing:
        raise RuntimeError("Case-insensitive path collision")
    names={}
    for old,newpath in changes.items():
        key=old.name.encode()
        value=newpath.name.encode()
        if key in names and names[key]!=value:raise RuntimeError("Ambiguous name "+old.name)
        names[key]=value
    cmake=ROOT/"CMakeLists.txt"
    original_cmake=cmake.read_bytes()
    targets={m.decode() for m in re.findall(rb"\b(?:add_executable|add_library)\((cst_[A-Za-z0-9_]+)",original_cmake)}
    targets.update(("cst_server","cst_client"))
    # Known native binary names including standalone regression executables.
    for target in targets:
        for ext in (".exe",".dll",".so",".a",".lib",".pdb"):
            names[(target+ext).encode()]=("csce_"+target[4:]+ext).encode()
        names[("lib"+target+".so").encode()]=("libcsce_"+target[4:]+".so").encode()
    names[b"CST_MANIFEST.json"]=b"CSCE_MANIFEST.json"
    pattern=replacement_pattern(names)
    modules={p.stem.encode():q.stem.encode() for p,q in changes.items() if p.suffix==".py"}
    ns=set()
    for p in files:
        if active(p) and p.suffix in (".cpp",".h",".hpp",".inc",".inl",".c"):
            ns.update(re.findall(rb"\bnamespace\s+(cst(?:_[A-Za-z0-9_]+)?)\s*(?:\{|::)",p.read_bytes()))
    if len(ns)<20:raise RuntimeError("Unexpected namespace inventory")
    nsmap={n:b"csce"+n[3:] for n in ns}
    nsalts=b"|".join(re.escape(n) for n in sorted(ns,key=len,reverse=True))
    qualified=re.compile(rb"(?<![A-Za-z0-9_])("+nsalts+rb")(?=\s*::)")
    declaration=re.compile(rb"(\bnamespace\s+)("+nsalts+rb")(?![A-Za-z0-9_])")
    alias=re.compile(rb"(\bnamespace\s+[A-Za-z_][A-Za-z0-9_]*\s*=\s*)("+nsalts+rb")(?![A-Za-z0-9_])")
    # Keep C ABI cst_* exports, CST_* environment, console commands, resource
    # paths, serialization markers and all persistent-data filenames intact.
    # Only unambiguous namespace references and declarations are renamed.
    for p in files:
        if not text_file(p):continue
        data=p.read_bytes()
        if b"\x00" in data:raise RuntimeError("Unexpected binary text file "+str(p))
        data=pattern.sub(lambda m:names[m.group()],data)
        if p.name=="CMakeLists.txt":
            data=data.replace(b"cst_",b"csce_")
        if p.suffix in (".cpp",".c",".h",".hpp",".inc",".inl",".py"):
            data=qualified.sub(lambda m:nsmap[m[1]],data)
            data=declaration.sub(lambda m:m[1]+nsmap[m[2]],data)
            data=alias.sub(lambda m:m[1]+nsmap[m[2]],data)
        if p.suffix==".py":
            for old,newname in modules.items():
                data=re.sub(rb"(\b(?:from|import)\s+)"+re.escape(old)+rb"\b",
                            lambda m:m[1]+newname,data)
            for target in targets:
                old=target.encode();newname=b"csce_"+old[4:]
                data=re.sub(rb"(['\"])"+re.escape(old)+rb"\1",
                            lambda m:m[1]+newname+m[1],data)
        if p.suffix in (".cpp",".c",".h",".hpp",".inc",".inl",".py",".yml",".yaml",".txt",".md"):
            data=re.sub(rb"\[CST(?=[ \]])",b"[CSCE",data)
        # Match historic log filters as well as current logs.
        if p.as_posix()=="tools/alpha.py":
            data=data.replace(b"if '[CSCE]' in line:",b"if '[CSCE]' in line or '[CST]' in line:")
        # Continue rejecting obsolete launchers (including old names)
        # rather than making them accidentally admissible after rebranding.
        if p.as_posix()=="ci/release_package.py":
            data=data.replace(b'{"csce_launcher.exe", "csce_gui.exe", "bin/csce_gui.exe"}',
                b'{"csce_launcher.exe", "csce_gui.exe", "bin/csce_gui.exe", "cst_launcher.exe", "cst_gui.exe", "bin/cst_gui.exe", "bin/cst_launcher.exe", "bin/cst_server.exe", "bin/cst_client.exe", "bin/cst_bridge.dll", "bin/cst_coop_menu.exe"}')
        if p.as_posix() in ("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py"):
            data=data.replace(b'{"csce_launcher.exe","csce_gui.exe","bin/csce_gui.exe"}',
                b'{"csce_launcher.exe","csce_gui.exe","bin/csce_gui.exe","cst_launcher.exe","cst_gui.exe","bin/cst_gui.exe","bin/cst_launcher.exe","bin/cst_server.exe","bin/cst_client.exe","bin/cst_bridge.dll","bin/cst_coop_menu.exe"}')
        write(p,data)
    for old,newpath in sorted(changes.items()):
        old.rename(newpath)
    # Translate historical import paths at validation time; do not rewrite
    # the original SHA-256 import record or its original names.
    mapping={p.as_posix():q.as_posix() for p,q in changes.items()}
    for p,q in changes.items():
        if p.as_posix().startswith("engine/openxray/"):
            mapping["upstream/"+p.as_posix().removeprefix("engine/openxray/")]="upstream/"+q.as_posix().removeprefix("engine/openxray/")
    path=ROOT/"docs/migration/csce-path-map.json"
    path.write_text(json.dumps(mapping,indent=2,sort_keys=True)+"\n",encoding="utf-8")
    validator=ROOT/"ci/native_source.py"
    source=validator.read_text(encoding="utf-8")
    anchor="def restore():"
    assert source.count(anchor)==1
    source=source.replace(anchor,'''def active_name(name):
    mapping = json.loads((DOC / "csce-path-map.json").read_text(encoding="utf-8"))
    return mapping.get(name, name)

def engine_name(name):
    return active_name("upstream/" + name).removeprefix("upstream/")

def restore():''')
    source=source.replace("NATIVE / rel(name)","NATIVE / rel(engine_name(name))")
    source=source.replace("require_file(ROOT / rel(name))\n    for folder in DIRS:",
                          "require_file(ROOT / rel(active_name(name)))\n    for folder in DIRS:")
    # The obsolete import entries retain their original literal names.
    source=source.replace('"ci/csce_lobby_api.inc"','"ci/cst_lobby_api.inc"')
    validator.write_text(source,encoding="utf-8")
    # Native filename references must resolve against active source tree.
    allfiles=[p for p in tracked() if p not in changes]+list(changes.values())
    for p in allfiles:
        if p.is_file() and text_file(p):
            if p.suffix==".py":
                ast.parse(p.read_text(encoding="utf-8-sig"),filename=str(p))
            if p.suffix in (".cpp",".c",".h",".hpp",".inc",".inl") or p.name=="CMakeLists.txt":
                data=p.read_bytes()
                if re.search(rb'#\s*include\s*["<](?:[^"><\r\n]*/)?cst_[^"><\r\n]+\.(?:h|hpp|inc)[">]',data):
                    raise RuntimeError("Old include in "+str(p))
    assert b"add_library(csce_bridge" in cmake.read_bytes()
    assert b"add_executable(csce_${app}" in cmake.read_bytes()
    print(f"PASS renamed {len(changes)} tracked files, {len(targets)} targets and {len(ns)} namespaces")
    print("C ABI, legacy environment variables, console commands, resources and saved data formats retained")
if __name__=="__main__":
    run()
