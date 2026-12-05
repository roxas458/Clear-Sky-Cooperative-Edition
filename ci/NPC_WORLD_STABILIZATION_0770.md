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
- Actual inventory UI, native item state serialization, transactional removal
  and receipt, save recovery, damage replication and remote action effects
  remain separate gameplay integration work. Do not enable a fake transfer or
  infer successful ownership from this diagnostic endpoint.

## Native inventory negotiation
- NATIVEGIVEREQUEST, NATIVEGIVEINBOX and NATIVEGIVEDECIDE add a session-local,
  bounded proposal/approval/decline/cancel workflow. Repeated request nonces
  are idempotent and conflicting retries are rejected. Only the exact live
  recipient can approve. Distance, identity and inventory revision changes
  invalidate pending/approved requests. Pending requests expire after 30 s;
  approval expires after 10 s if not otherwise invalidated. No state persists
  across server restarts because no item mutation occurs.
- Approval is not a transfer receipt. Native item serialization, durable
  commit/recovery and the in-game inventory UI remain unimplemented.

## Native inventory offer UI (candidate)
- Right-click an unequipped, owned, non-quest item in the ordinary inventory
  near a verified native peer and choose `CST: Offer to <name>`.
- F8 in the ordinary inventory requests the current offers, including when
  the inventory is empty. The nearest verified peer is selected; the exact
  selection is rechecked on click. An incoming offer can be approved or
  declined, and an outgoing active offer can be cancelled.
- The bridge sends one bounded request on its existing worker connection,
  invalidates results on session reset, and never opens a second connection.
  The server compares the selected item metadata against its fresh native
  inventory observation before creating a request. No native item mutation,
  item payload migration or durable delivery is implemented; the UI states
  this explicitly. Equipped and quest items are excluded at the UI boundary.
- Windows validation and two-client UI testing remain required.
