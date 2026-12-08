# Clear Sky Together 0.30.0 — Alpha Milestone

Status: experimental alpha candidate, **not a validated game release**. This milestone freezes new gameplay work while the accumulated source overlays are built and tested. A successful CI run is a prerequisite, not proof of a playable campaign.

## Gate A — build
- Apply all 32 overlays on the pinned OpenXRay revision.
- Compile and run existing Debug CTest, protocol and DLL regression tests; compile Release and Mixed engine.
- Check staged engine hook, launcher self-tests, x64 package, SHA-256 manifest.
- If any step fails, do not distribute a partial package. Inspect the failed job step and diagnostics artifact, fix the exact error, and rerun. No bypass of failed tests.

## Gate B — closed gameplay test
- Separate test installations and backed-up saves; same verified package on both PCs.
- Verify single-player launch, host/guest connection, F9 interface, loading and transitions, reconnect and restart.
- Compare campaign journals, test checkpoint history and stash quarantine. Do not automatically load or merge saves.
- At least one hour of two-PC testing on a trusted private network; document observed crashes, desync and performance.
- Public distribution also requires license review and an explicit release decision.

## Known limitations
No full authority over the original story scripts, dialogs, individual save merge or all A-Life state. The original game is required. The server is not authenticated; do not expose it to the public Internet. Use ALPHA_TEST_GUIDE.md and STABILITY_TEST_PLAN.md. All manual test gates remain pending until observed.

## Build evidence
A completed successful GitHub Actions run must refer to the exact candidate commit. The generated manifest contains the source and engine commits and gameplay_validated=false. Never rename an older build as 0.30.0.
