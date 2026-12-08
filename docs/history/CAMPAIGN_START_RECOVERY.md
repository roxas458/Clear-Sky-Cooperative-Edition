# Campaign startup recovery — 0.66.0 hotfix candidate

A failed in-game transition was reported as FATAL ERROR without an engine
log. Its root cause is not established. Do not claim this patch fixes that
crash or native NPC replication.

Changes:
- A managed started host with a valid zero-revision boot plan can queue the
  first named save even when reopening an empty campaign through Continue.
  Previously this required the fresh-create marker. Guest, malformed plan,
  nonzero revision and not-started runtime remain excluded. Server first-only
  and owner checks are unchanged.
- Opt-in manual fresh-host startup: from a Command Prompt in the game root,
  run `set CST_MANUAL_START=1` then `start "" "bin\xrEngine.exe"`.
  Create and enter the lobby as usual. On the restarted host choose New Game
  manually. The network profile and boot plan remain armed. This is diagnostic,
  not a fix for all native engine crashes. Default auto-start and checkpoint
  loading are unchanged.

Acceptance (disposable profiles, identical builds):
1. Normal solo New Game before creating a campaign.
2. Fresh named campaign, default automatic host startup.
3. Reopen an empty campaign via Continue, manually start a game, wait for
   Online, save cst_start. Verify first publication and waiting guest transfer.
4. Fresh named campaign using opt-in manual startup, same save and transfer.
5. Existing published checkpoint remains unchanged by first-only publication.
6. Both clients use the same checkpoint; compare NPC roster/positions and
   behavior. Divergence remains an unresolved gameplay issue.

No user saves or campaigns should be removed. Windows CI and real gameplay
must be tested separately. The hotfix retains version 0.66.0 and requires
matching package manifests on both clients.
