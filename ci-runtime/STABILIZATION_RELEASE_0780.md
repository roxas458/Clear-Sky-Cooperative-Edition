# Clear Sky Together 0.78.0 — Stabilization Release candidate

Source preparation only. The previous playable package is Build 96 (0.77.0).
This candidate has not been generated, compiled, packaged or playtested.
The experimental channel and explicit build trigger are unchanged.

## Changes since Build 96

- 0.77.1 — bounded same-cell NPC route handover and aggregate positional diagnostics.
- 0.77.2 — stationary rest tolerance, fresh-grant recovery and phase jitter guards.
- 0.77.3 — registry identity checks, scheduler request epoch and population history freshness.
- 0.77.4 — STORYREAD2 distinguishes independent host quest uploads from repeated reads.
- 0.77.5 — encoded literal dialogue captions, replay watermarks and independent choice HUD.
- 0.77.6 — bounded door pose confirmations and rejection diagnostics.
- 0.77.7 — exact request/response matching and one native debit per actor incarnation.
- 0.77.8 — reused A-Life indices, combined NPC index passes and reusable dynamic read buffer.
- 0.77.9 — authority-window invalidation, cached quest age and post-grant inventory evidence.
- 0.78.0 — Russian main-menu label (Кооператив), using the existing native language/encoding detection; English fallback remains Cooperative. Package, browser, server, hook, diagnostics and release checks use 0.78.0.

## Acceptance checklist (not yet run)

1. Generate all 77 ordered overlays and run the generated-source preflight.
2. Run the single approved Windows x64 build and all CTest cases; verify the ZIP and SHA-256.
3. Start bin/xrEngine.exe in Russian and English. Check the main menu on a fresh game and after a save exists, correct label, font, selection and opening the same native cooperative page.
4. Use copies of the campaign saves and two matching 0.78.0 clients; keep prior backups. Check NPC routes, stationary and finite animations, disconnect/reconnect, map changes and ordinary exit. Do not force background simulation.
5. Check main/side objective progression, repeated and delayed journal observations, dialogue choices and localization. Existing guarded objective completion is not full script or reward replication.
6. Compare doors and other world objects; confirm protected objects and native scripts remain unchanged.
7. Test direct bread, bandage and medkit transfers, retries, delayed inventory scans and save reload. Other item types remain unsupported.
8. Compare actual frame times and logs against Build 96 under the same test conditions. FPS improvement and full synchronization are not established.

The package must remain experimental until the above gates pass.
