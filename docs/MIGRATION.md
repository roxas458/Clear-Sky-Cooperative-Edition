# Native source migration

## Approach
The legacy branch is preserved. The migration workflow runs the original
source generation and all its static/generated audits once at the exact
pinned OpenXRay revision. Only after these pass does it commit the generated
CST directories and the complete changed/new engine files under
`engine/openxray/`, preserving source bytes and an SHA-256 import manifest.
It does not publish binaries, original game assets, saves or credentials.

The unchanged engine and third-party submodules are deliberately not
duplicated. This is a direct source overlay of complete files, not a series
of text-patching scripts. The old archive and historical generator remain in Git history and the
legacy branch. They have been removed from the active main tree together
with their obsolete input copies and legacy workflows. They are not
invoked by the new build. The original import manifest is retained;
two retired generator-only required entries are explicitly excluded by
the direct-source validator. Unique historical notes are in docs/history.

## Local Windows build (after successful import)
Install Git, Python 3.12, CMake, Visual Studio 2022 with C++ tooling and
NuGet. From the main branch:

```powershell
git clone --branch main https://github.com/roxas458/Clear-Sky-Cooperative-Edition.git
cd Clear-Sky-Cooperative-Edition
git clone https://github.com/OpenXRay/xray-16.git upstream
git -C upstream checkout e973013044fd9afcfa4eb214a811988d14b71a0d
git -C upstream submodule update --init --recursive
python ci/native_source.py restore
python ci/native_source.py validate
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

For engine and package compilation, the new native Windows workflow
retains the original NuGet/MSBuild, CTest, wire tests and ZIP verification
commands. The engine sources edited by CST are in `engine/openxray/`.
Do not edit disposable `upstream/` without copying changes back.

## Acceptance and rollback
1. The source-only migration audit must pass and the snapshot commit must exist.
2. Run the new direct-source Windows workflow and compare outputs and tests.
3. Test two clients, loading saves, NPC/player animation, and performance.
4. Promote a validated build to a release only after those checks pass.
At the owner's request the imported source tree is visible on `main` before
Windows/gameplay validation. This is a source candidate, not a certified release.
The untouched `cst/0.16.4-lan` branch and imported commit
`dc77ef71a948e547e7516b462c5a051a21d7a0e4` are rollback paths.
The old Windows workflow remains available on the legacy branch. No source-only success implies binary
or gameplay success. Distribution version remains 0.79.0 during migration.
