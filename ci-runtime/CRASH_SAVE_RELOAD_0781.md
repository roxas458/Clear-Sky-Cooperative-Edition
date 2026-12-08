# 0.78.1 Crash & Save Reload Fix (source milestone)

Build 101 guest diagnostics report a host departure after a save-reload
incident. The host crash stack and host log are unavailable; the exact
fatal error is not established.

Changes:
- Stop native cooperative frame processing during level load, reload and
  shutdown; explicitly revoke world-ready at quickload entry.
- Bind remote pose-cache publication to the existing world generation,
  the local pose request and the pending HIDE flag.
- Retire native handles only against the level/server scope that owned them.
  Guard absent reservation pointers before dereference.
- Log reload entry and return from restart_simulator.
- Add a standalone regression for the world phase and stale pose replies.

Do not rewrite game saves, force background simulation, change the wire
protocol, or claim crash recovery until a two-client reproduction passes.
The distribution identity stays 0.78.0 until the next approved release build.

Acceptance: host and guest load last save after an in-game death; test
same-map reload twice, guest disconnect/rejoin, manual save and return to menu.
Verify no stale peer replicas, no crash, and native saves still load.
Inspect both client logs if available. Local reload guard is not a coordinated
campaign rollback protocol. FPS, NPC and player interpolation remain separate work.
