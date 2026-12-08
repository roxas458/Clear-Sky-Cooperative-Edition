"""CST 0.30.0: release metadata, documentation and generated source checks.
Build retry 1: fix the 0.17.0 zone HUD anchor to match 0.16.8.
Build retry 2: avoid Windows near macro in native zone squad code.
Build retry 3: check the actual game state API before native stash spawn.
"""
from pathlib import Path
from shutil import copyfile

def edit(path, old, new, count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

hook=Path("upstream/src/xrGame/cst_engine_hook.hpp")
edit(hook,'row("CLEAR SKY TOGETHER 0.29.0",','row("CLEAR SKY TOGETHER 0.30.0",')
edit(hook,"[CST 0.29.0] frame hook active:","[CST 0.30.0] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.29.0","0.30.0")
old=Path("ci-runtime/CST_0.29.0_README.txt")
new=old.with_name("CST_0.30.0_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.29.0 - Release Preparation","0.30.0 - Alpha Milestone",1)+"""

Alpha Milestone: the Windows workflow checks the full ordered source
overlay chain and generated build identity. After all existing automated
tests and launcher self-tests pass, it stages a separate experimental ZIP
with SHA-256 per-file manifest and source/OpenXRay commit IDs. The ZIP is
read back and checked before artifact upload. No automatic public release.
Read ALPHA_TEST_GUIDE.md and verify the extracted package before installing.
No claim of validated game compatibility or completed manual playtesting.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.29.0","0.30.0")+
    "\n0.30.0: экспериментальный ZIP с манифестом SHA-256 и идентификаторами коммитов. "
    "ALPHA_TEST_GUIDE.md — установка, диагностика и обязательные испытания. "
    "Сборка вручную, публичный релиз не создаётся.\n",encoding="utf-8")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/VERIFY_CST.ps1","ci-runtime/VERIFY_CST.ps1")
copyfile("ci/ALPHA_MILESTONE.md","ci-runtime/ALPHA_MILESTONE.md")
print("CST 0.30.0 Alpha Milestone overlay applied")
