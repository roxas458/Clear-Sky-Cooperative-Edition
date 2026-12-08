# Clear Sky Together 0.50.0 — Cooperative Beta candidate

This is an experimental beta candidate, not a certified playable beta. The Windows workflow builds automatically on pushes to cst/0.16.4-lan; manual dispatch remains available, including source_only. The artifact remains EXPERIMENTAL, with gameplay_validated=false in its manifest. Do not mix builds or replace the original game resources. Use your own legitimate Clear Sky installation and a separate test copy. Back up profiles and closed campaign folders before updating.

## Start

1. Download the artifact only after the Windows job succeeds. Check the ZIP with verify_beta_zip.py (Python 3.12; pass --sha256 with the expected trusted digest if available). VERIFY_CSCE.ps1 remains available for extracted-file checks. These are integrity checks, not signatures or malware scans.
2. Extract into a separate compatible game copy, preserving original fsgame.ltx and game resources. Launch CST_LAUNCHER.exe or enter Cooperative Beta from the original main menu; the latter opens an original-style in-game cooperative page, not a desktop window.
3. Create a new named campaign or resume an existing test campaign; choose 1–4 slots. Guest chooses Join by IP, enters the known trusted LAN address and their own name. Select Mode to cycle Create, Continue and Join. Select a field, type ASCII, press Enter to confirm or Esc to cancel. Check connection / campaign performs a read-only check. Start checks again and restarts the engine only when ready. The hidden helper starts the existing isolated profile; the host server console is minimized and available for shutdown. Continue uses the campaign ID and reads the stored owner/slot count. The full saved-server browser remains in the external fallback; native page supports direct IPv4. This does not reserve a slot or authenticate a player. The existing external launcher is still available.
4. Load compatible local saves manually. Start with two real players. Verify F9 diagnostics, movement, map changes, disconnect/reconnect, checkpoint publication/fetch, character profile reads, and campaign consistency. Never open the server to the public internet; optional access tokens are unencrypted. Do not share token files or logs containing private information.

## Limits

Four gameplay slots remain. 8/16/32 are isolated synthetic replication lab sizes, not playable modes. The engine is still host-relay/local single-player simulation, not a centralized dedicated X-Ray world. NPC observations, quest journals and character profiles do not automatically restore native objects or synchronize all scripts, dialogue, rewards or individual inventory. No beta certification or in-game success is inferred from compilation.

## Report

Record CST version, source/OpenXRay commits, mode, number of actual clients, map, reproduction steps, expected vs actual behavior and sanitized log excerpts. No personal paths, IPs, credentials or save files without review. Do not mark checks as passed without evidence. Source-only, Windows compilation, TCP/DLL/CTest, archive verification and real two-PC play are separate gates.
