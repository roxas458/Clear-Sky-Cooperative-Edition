# CST 0.74.8 — Native Seamless Transition (phase 1)

Build 74 (0.74.7) compiled successfully; the user confirmed normal old-engine shutdown and successful cooperative restart. Preserve that known path. Full no-restart gameplay is NOT enabled in this phase.

The existing `cst_fs_lab` command now exercises three disposable locator profiles, representing solo, host and guest, in one process. It cycles between them three times, verifies indexed files, rejects busy readiness, injects a partial alias failure at each of four positions and refresh failure, and verifies recovery. The actual global FS is not changed. The coordinator checks eight readiness conditions and latches a failed rollback so another switch cannot silently proceed. The C++ contract fixture also tests all eight readiness conditions and the recovery latch.

Production prerequisites still outstanding: prove quiescence of every filesystem consumer, own both profile locks, close/reopen logs and rebind settings safely, handle active native level and UI caches, bind the existing server admission ticket/checkpoint to the current process (without weakening ticket checks), reset bridge/session state, verify rollback and only then publish the new profile. Do not enable remount merely by setting readiness flags to true. Keep normal staged worker handoff until these are implemented and Windows gameplay tests pass.

Manual validation after an explicitly requested build: start bin/xrEngine.exe, run cst_fs_lab at the menu on a disposable installation, check PASS and logs, then test ordinary cooperative entry and return; verify that the old known-good handoff is unchanged. This phase does not certify full seamless transition. No automated build requested.
