# S.T.A.L.K.E.R.: Clear Sky — Cooperative Edition

**Clear Sky: Cooperative Edition (CSCE)** is an independent experimental cooperative modification for S.T.A.L.K.E.R.: Clear Sky, based on OpenXRay. It is not an official edition of the game.

**Development milestone: 0.79.9 — Native Build & Compatibility Validation**  
**Runtime distribution: 0.79.0 (Build 103 last playable baseline).**

Native source and CSCE branding migration complete; full Windows and gameplay validation pending. See [validation plan](docs/NATIVE_VALIDATION_0799.md). The planned 0.80.0 distribution name is `CSCE-0.80.0-Windows-x64.zip`. Current version numbers and experimental status are unchanged. The technical naming migration is documented in [docs/REBRANDING.md](docs/REBRANDING.md). Legacy ABI, configuration and save identifiers remain for compatibility.

## Source layout

The following directories contain directly editable source files:

| Path | Purpose |
| --- | --- |
| `src/` | Cooperative networking, server, bridge and launcher |
| `engine/` | Integration headers and helpers |
| `engine/openxray/` | Complete modified/new OpenXRay source files at their original relative paths |
| `tests/` | C++ regressions and integration tests |
| `tools/` | Developer tools |
| `ci-runtime/` | Runtime configuration and documentation |
| `windows/` | Windows project/build support |
| `CMakeLists.txt` | Root C++ build definition |
| `ci/` | Validation, integration tests and packaging tools |
| `docs/migration/` | Import provenance, source inventory and upstream license |

Unmodified OpenXRay and its dependencies are fetched from the pinned commit `e973013044fd9afcfa4eb214a811988d14b71a0d`. The directly tracked engine replacements are copied onto that checkout; the regular native build does not replay the 77 historical Python overlays.

## Build and verification

The native C++ source tree is now the primary development tree on `main`. The original `cst/0.16.4-lan` branch remains available for rollback. The imported source snapshot and previous generator are preserved in Git history. Use the **CSCE native source Windows build** workflow on `main` for validation and builds. It retains the existing Windows CTest, wire integration and packaging pipeline. Local instructions and migration details: [docs/MIGRATION.md](docs/MIGRATION.md).

## Repository maintenance

The obsolete bootstrap ZIP, historical generator scripts and their intermediate C++ and documentation inputs have been removed from the active tree. The active source, runtime guides, tests and original import manifests are preserved. Historical material is available in the [legacy branch](https://github.com/roxas458/Clear-Sky-Cooperative-Edition/tree/cst/0.16.4-lan) and [audited native import](https://github.com/roxas458/Clear-Sky-Cooperative-Edition/commit/dc77ef71a948e547e7516b462c5a051a21d7a0e4).

## Project status

Experimental, up to four participants. A successful source import is not a successful Windows compilation or a two-client game test. The original game files and private saves are not included. OpenXRay remains subject to its own licensing; see its license copied during the migration. CST redistribution licensing review is still pending.
