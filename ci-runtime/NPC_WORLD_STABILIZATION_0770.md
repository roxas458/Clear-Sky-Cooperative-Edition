# CST 0.77.0 — NPC & World Stabilization

Experimental Windows x64 candidate; gameplay acceptance is not yet complete.
This milestone integrates Build 85–89 NPC, route, animation and lifecycle fixes,
and restores stock focus behavior. No forced background simulation, save format
migration, new wire protocol, or changes to the pinned OpenXRay revision.

## Changes
- Preserve the exact identity/profile/instance checks for live NPC bindings.
- Apply the same 2500 ms freshness boundary to contiguous and coalesced snapshots.
  Reject stale duplicate revisions without resetting the revision watermark.
  Only living instance-tagged human NPCs can retain evidence across a small gap;
  missing or changed identities still require new confirmation.
- Keep the Build 89 in-flight route jitter suppression and reached-point path
  guard; retain native graph, restriction and protected-NPC checks.
- Keep Build 86 compatible seated presentation and finite-animation handling.
  Native animation ownership still takes priority; visual agreement is not exact
  phase synchronization.
- Keep Build 89 per-axis position diagnostics, gap age/reset logs and separate
  animation lease validity diagnostics.
- Version the engine hook, server browser, client tools, packaging, test
  expectations, source manifest and ZIP verification consistently as 0.77.0.

## Acceptance checklist
1. Run all 77 ordered source overlays, generated preflight and beta audit.
2. Run CTest, wire regressions, Windows x64 engine build and package verification.
3. Install on separate test profiles; verify the manifest and engine hook version.
4. Test host and guest on separate PCs where possible. If using a single PC,
   record focus switching, graphics settings, FPS and session duration. Do not
   assume a paused background client is evidence of a new network defect.
5. Observe the same ordinary NPCs at rest and in movement; compare matching
   identities, route rejects, gap age/reset, per-axis position errors and rest
   lease releases. Verify protected NPCs, dialogue and existing quest behavior.
6. Verify clean disconnect, reconnect, map change, and normal exit without
   altering production saves. Do not certify multiplayer from compilation alone.

## Player interactions (additional 0.77.0 candidate)
- Read-only NATIVEGIVECHECK validates the sender/recipient identity, fresh complete
  native inventory observations, exact item/revision, unequipped state and
  distance up to 3 game units. It is not a transfer and never edits inventory.
- Local-player game projectiles can be consumed on a fresh native peer contact
  after normal world/object occlusion. Contact geometry is approximate and no
  damage or native server event is sent to the client-only object. Test both
  standing and crouched peer presentation, occlusion and disappearance.
- Remote damage replication and remote action effects still require gameplay integration.

## Native supply transfers in 0.77.0

In a named cooperative campaign, open the normal inventory, right-click a single-use
bread, bandage or standard medkit in the backpack, and choose a nearby player by name.
The recipient can open the inventory and press F8 to accept or decline. Each menu
entry retains its original peer binding. English and Russian prompts distinguish
the older negotiation protocol from an offer that moves an item.

The game thread verifies ownership, native object name, unused portion, condition,
upgrades and story identity before destruction. The server requires evidence of
removal before it releases the credit. The recipient creates a marked native item
under its local actor, restores the condition and acknowledges the observed item.
The named campaign keeps the ordered journal in `native_give.cst`. Actor saves
carry the campaign identifier and the pending or completed operation. Reloading an
earlier save can replay its own side of a transaction. An ambiguous operation can
remain pending when its item can no longer be identified.

Validation still requires two Windows game clients. Check both directions, multiple
nearby recipients, repeated clicks, condition after quicksave/quickload, and
disconnection before debit, between debit and credit, and before the final
acknowledgement. Include a second transfer after recovery and an old unmodified
actor save. Examine both native inventories after consuming a delivered item.

## Build 91 — NPC State Manager & Animation Recovery
Build 90 logs showed fifteen guest state_mgr_locked planner failures (none on
host), no repeated route failures, no binding history reset and one recorded
playback release with a valid time lease but obsolete generation. These are
observations, not proof of a single root cause.
- Native finite queued transitions, root/controller actions, global owners
  and pending callbacks now defer ordinary CST route/idle claims. A live
  non-finite native loop alone does not force the deferral. No forced native
  unlock or script queue clearing; normal scheduling retains control.
- Native callback dispatch retains priority for the entire animation update;
  CST playback release preserves native pairs when a native owner takes over.
- Seated continuation still requires the immediately following generation,
  live original deadline and compatible posture; no unconfirmed lease extension.
  New handover rejection reasons and transition_deferred counters support testing.
- Keep Build 90 precise route/jitter and binding safeguards, item delivery and
  standard focus behavior. Verify both NPC state-manager and item-transfer
  gameplay on Windows; no actual item transfer was attempted in the Build 90 test.

## Build 92 — direct native delivery
- Native menu selects NATIVEGIVESELECT3 directly: the sender's click queues the
  same durable debit/credit operation without an F8 recipient decision. Legacy
  SELECT2 offers remain compatible. Direct requests cannot silently become
  pending offers if delivery cannot start; nonce and journal guards remain.
- Server logs queued/debited/delivered transaction stages without claiming
  success before receipts. F8 can inspect status. Supported supplies unchanged.
- User reports initial transfer worked, but no transaction receipts in supplied
  logs. Windows validation and live repeat tests required.

## Build 92 — native locomotion/rest arbitration
- Build 91 guest log: 540 reconciliation samples, 508 with 15 matches, 31 with
  14 and one initial zero; no history reset or state_mgr_locked. 54 position
  samples, median 2.0325 m, max 14.620 m. Eighteen rest playback releases;
  transition_deferred stayed zero. Visual sliding reported by tester.
- Rest playback now requires both native current and target Stand, a reached
  checked exact goal (if present), and stationary speed. This does not change
  route goals, NPC binding policy or the existing authority deadlines.
- Reject and release inconsistent rest with locomotion_pending diagnostics.
  This is a conservative candidate, not confirmation of the sliding root cause.

## Build 93 — dialogue choice HUD, quest evidence continuity, seated handover
- Build 92 logs confirm one bandage transfer (queued, debited, delivered and both native receipts). 49/52 NPC snapshots matched 15; 110 transition deferrals; five generation-invalid rest releases; eight position samples, median 2.586 m, max 6.193 m. Three initial/renewed zero-match samples; no history reset or state_mgr_locked.
- Both host and guest publish the actual selected localization key, independently of the existing NPC dialogue hold. The latest recent same-map peer choice appears at the right side of the native HUD. This is observation only, not dialogue execution or quest progress. A rapid sequence can supersede an older choice before polling.
- Quest fallback cache retains identical existing evidence without extending timestamps or counting as a second observation. Changed identity/revision/journal clears evidence. This repairs a potential continuity failure only; missing task creation and scripted campaign progression remain unsupported.
- A confirmed near-terminal transition into seated posture may bridge the next seated clip within the original deadline. Preserve route checks and generation boundaries. No guarantees of perfect NPC synchronization.
- Compile and live-test the HUD in normal and dialogue views, host/guest both directions, task progression, and seated/moving NPCs; no CI run requested yet.

Follow-up review: terminal handover requires measured local and observed host
phase in 950..999, never unknown phase 1000. Respect hidden HUD setting.
Guest quest evidence/compare diagnostics are throttled to eight seconds.

## Build 95 — Advanced NPC Reconciliation & Native Quest Proof
- Retain identity only for a short observed protected interval of an already
  confirmed, unique, same-instance living non-story NPC pair. On protection
  clearing, a fresh observation may reacquire native route only; all animation,
  health, name, props and audio confirmation still require new evidence. Absence,
  ambiguity, reuse, stale time and scope change clear the retained proof.
- Native upright walk may use normal run gait beyond 6 m, with 3 m release
  threshold. No teleport, speed multiplier, graph bypass or new background work.
- Existing declarative additional tasks now qualify for the same two-reply
  proof as story tasks; timed tasks are excluded. Explicit positive conditions
  can be confirmed even in a partial observed flag census; missing flags never
  count as evidence. Preserve no-side-effect checks and native manager path.
  This is not arbitrary task creation, Lua synchronization or shared rewards.
- Dialogue choice receipt logged by sender/serial/key for manual verification.
- No changes to native item transfer; Windows compile and live validation pending.

Build 95 prevalidation review:
- Route-only recovery now also fingerprints the previous squad/subgroup; both
  peers changing groups together does not inherit the previous route proof.
- Fix historical quest journal regression expectation for explicit positive
  conditions in a partial flag census. Evidence diagnostics distinguish partial
  positive proofs from missing observations; separate side-quest counts and
  bounded missing/differing-task identifiers are visible in diagnostics.
- Native topic clicks publish DialogCaption rather than the possibly empty
  opening phrase. Choice transport prioritizes a new click (250 ms minimum
  interval); idle poll remains 1200 ms. Identical frames cannot renew the
  local choice timestamp. Scope feed to current host. Log actual local capture.
  Latest-choice mailbox remains coalescing, not reliable history of every click.
- No change to native item transaction logic, persistent campaign files or CI marker.

Build 95 Windows validation hotfix: the final task-manager overlay must
replace all three matching declarative guards (local child delay, remote
completion, local root delay), not two. Build 95 stopped during source
generation before compilation; require all three in generated preflight.
