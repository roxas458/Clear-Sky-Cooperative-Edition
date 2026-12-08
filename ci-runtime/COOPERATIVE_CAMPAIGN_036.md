# CST 0.36.0 — Cooperative Campaign

## Scope and implementation

Named campaigns have a durable host-attested quest reference for the latest committed checkpoint. The server stores story_anchor.cst in the existing locked campaign directory, containing the checkpoint revision, size, checksum and complete observed host journal. No disk record is created until the host explicitly anchors a save. Once bound, a reference is immutable for that checkpoint revision. Publishing a newer save marks the old reference stale until the new one is explicitly anchored. A missing reference does not invalidate the original save. Disk corruption or a checksum mismatch for the same revision rejects startup. Old campaign directories without a reference remain supported.

The reference describes what the host's journal reported when the command was accepted. It does NOT prove that the journal is the content of the original X-Ray save; the host must save/publish and anchor without advancing quests between these operations. The two records are independently committed, not a transactional native save merge.

## Workflow (after manual build)

Use the named campaign server mode from ARCHITECTURE_032.md. Ordinary legacy launcher sessions do not enable persistent story anchors. Host loads and saves a trusted original campaign, publishes the checkpoint using the existing cst_campaign publish command, checks the published revision via checkpoint history, then enters:

    cst_story anchor <checkpoint_revision>
    cst_story recovery

The first command requires a fresh complete known host journal on its currently reported map and an exact story revision. If the journal changed during command delivery, retry after reviewing the state; never blindly overwrite a reference. Participants use cst_story recovery to distinguish live-host journal comparison from saved-reference comparison. These commands reuse the existing asynchronous story channel; wait for its result in the console, not just the queued message. The host can run the existing strict group travel mode and participants can use cst_story ready/unready once aligned.

For late join/restart, fetch the agreed checkpoint using existing cst_campaign fetch, load manually through the original menu, and compare again. Loading a host save copies the host's character and world. Individual actor saves are not yet merged. Keep backups. The live journal can legitimately diverge from an older bound reference as the campaign progresses.

## Raw protocol (after JOIN)

- CAMPAIGNANCHOR <expected_story_revision> <checkpoint_revision> -> OK CAMPAIGNANCHOR <revision> or explicit error
- CAMPAIGNBASE -> CAMPAIGNBASE 1 CSTPROGRESS1 <checkpoint> <size> <checksum> <journal> when bound
- CAMPAIGNRECOVERY -> CAMPAIGNRECOVERY 1 <disabled|unbound|stale|bound|disk_fault> <latest_checkpoint_or_0> <reference_revision_or_0> <live_comparison> <baseline_comparison>

Live comparison: local_missing, host_missing, aligned, diverged. Baseline comparison: unavailable, local_missing, aligned, diverged. Only fresh complete known journals are compared. Reuse existing story state and validation. No client can author the reference unless it is the current host connection; names are still unauthenticated, so use trusted private networks only.

## Remaining work

Actual authoritative quest execution, script information portions, rewards, NPC dialogue, multi-actor ownership and unified A-Life are not implemented. Existing strict travel only governs CST voluntary travel; it is not a guarantee of native script-directed transitions. No new quest mutation or forced progression path is introduced. Dedicated-world probe and native remote actors still require validation. Unit and TCP tests are added to the manual workflow, not executed here. The next Shared Saves milestone should separate authenticated player state from native world checkpoints and explicitly manage crash recovery.
