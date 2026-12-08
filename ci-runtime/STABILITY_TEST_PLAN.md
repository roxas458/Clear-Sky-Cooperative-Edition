# CST 0.24.0 manual validation gate

Back up the isolated LAN profiles and persistent session directory. Do not use valuable campaign saves.
1. Run the existing manual Windows workflow on this branch. All overlays, CTest, protocol/DLL tests and packaged hook verification must pass.
2. Launch local two-player test, join, load same map, open/close F9 panel repeatedly, toggle HUD; verify original menu input and save screenshots.
3. At Checkpoint press Enter once, disconnect or change host, reconnect with same names, verify first Enter never queues fetch. Hold Enter; verify one press is not confirmation.
4. Publish a valid named test save, fetch while guest remains in pause, wait for RECEIVED; verify save appears after reopening original Load Game. Cancel/interrupt transfer; verify no overwrite of existing saves.
5. Request readiness while paused; check actual server response. Change map and retry only after fresh journal; no automatic quest completion.
6. Restart persistent server while both clients are connected. Verify roster, journal and network counters recover; verify old confirmations are cancelled.
7. Trusted LAN/Radmin VPN: two clients, repeat quick loads, map changes, disconnection, clean exit and restart for at least 60 minutes. Record engine/server logs and observed latency/RAM, not invented estimates.
8. Compare single-player mode with CST disabled; then enable experimental A-Life features one at a time on backed-up profiles. Any crash, duplicate items, incorrect save or broken story is a release blocker.

No public exposure of the experimental unauthenticated server. Do not call a source version a stable release until these gates pass.
