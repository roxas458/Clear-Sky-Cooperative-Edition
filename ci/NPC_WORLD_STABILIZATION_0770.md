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
