# CST 0.66.0 — Campaign Stabilization (validation candidate)

This update does not add another game mechanic. It addresses live-admission
lifecycle and moves the accumulated campaign work into full Windows CI.

## Fixed

A late entrant could previously keep the control room reserved by polling
after the initial release period or ticket expiry. The server now enforces
a 60-second pre-ticket deadline, a 120-second ticket deadline and the
existing sealed-ticket lifetime. Polling does not renew those deadlines.
PREABORT also expires the live reservation, even while the control socket
remains open. These changes apply only to the active campaign join path;
the ordinary pre-game room and first-start guest wait retain their rules.

## Verified locally

C++17 tests were rebuilt and executed on Linux with g++:
- live admission, host and revision binding, one-use sealed tickets,
  cancellation and hard expiry: PASS. Tested git blobs
  c1bdda026301162b448d0094fb9fc149307be7a8 and
  b4a7268efb7d1d7ed23e5a1fed64fc0f6f6d905c.
- dialogue snapshot and ownership/expiry regression: PASS. Tested blobs
  b8c78899078153f8848bd07dd95fdbfbe929ad29 and
  2438c44d9f91bcf60bb83fdda104f557d7c8302d.
- quest progress comparison model: PASS. Tested blobs
  558db4807f81b9092a5cdeb107a2092be8f327be and
  b99ccaebc1f88ee50bda97125ddc26a33e8b5c38.

The full Windows build and integration tests must succeed before distributing
the package. A successful CI build is not proof of working gameplay.

## Manual playtest gate after a green build

Use matching builds and disposable profiles on a trusted LAN.
1. Host creates a named campaign; guests enter and wait for first save.
2. Host finishes the original introduction and creates a named save.
   Verify first-checkpoint publication, guest transfer and loading.
3. Compare quest journals and host dialogue observations on the same map;
   verify stale observations disappear and divergent quests are not
   incorrectly reported as shared completions.
4. Save, leave, continue the same named campaign; check profile isolation.
5. Keep the host running, join via the latest checkpoint, cancel a join,
   change the published checkpoint during a transfer and retry.
6. Verify level changes, disconnects, reconnects and original solo startup.

Record exact build, steps, logs, expected and actual outcomes. Do not mark
the campaign stable until the real game passes those checks. Shared camera
preview and dialogue snapshots remain experimental; they do not replay
story callbacks. Quest synchronization is observational and checkpoint
recovery is not live world cloning. No shared introduction or independent
persistent guest story actor is certified.
