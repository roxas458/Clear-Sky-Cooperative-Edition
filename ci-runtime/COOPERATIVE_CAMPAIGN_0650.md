# Clear Sky Together 0.65.0 — Cooperative Campaign

## Implemented

The native Create server flow records whether it actually started a fresh local
named campaign server. After lobby approval and ticket-bound PREPLAN validation,
only that creating host with revision zero receives CST_BOOT_NEW=1. The worker
validates this marker against its isolated host role and the boot plan before
signaling readiness. A marker combined with a checkpoint, a guest role or an
invalid plan is refused. Legacy workers clear the marker. In the verified Clear
Sky profile, the first eligible main-menu frame starts the original new-game
command only for this explicit host action; it retains the current difficulty.
A resumed campaign without a published checkpoint does not automatically start
a new story. Guests without a checkpoint remain at the main menu; they do not
automatically launch an independent introduction. The existing manual flow
remains available for testing.

## Development test procedure

1. Use identical builds in disposable Clear Sky installations on a trusted LAN.
2. Create a fresh campaign ID in Cooperative, join the lobby from the guest,
   ready both participants, release the lobby and enter from both clients.
3. Verify that only the fresh host requests the native new-game introduction.
   The guest should remain at the isolated main menu and show the no-checkpoint
   status. This is not a shared cutscene test.
4. Host: finish the original introduction, manually save at a stable location,
   publish that save through the existing cst_campaign publish command and
   verify its status. Leave the game and close all clients. Use the existing
   named-campaign server and stop/reopen it if necessary after it becomes idle.
5. Continue the named campaign through the native lobby. Both clients should
   receive the same published checkpoint via PREGET and load it using the
   original game loader. Check the revision and logs; report any divergence.
6. Verify that an existing empty campaign, a corrupted checkpoint, and a
   resumed campaign never trigger an automatic new-game command. Confirm
   ordinary single-player and previous launcher modes retain their behavior.

## Validation and limitations

Local C++17 model regression passed with -Wall -Wextra -Werror -pedantic -O2.
Exact Git blobs: csce_campaign_boot.hpp 86ec51394ad7b143218c2b8ac6ae61df618500dc
and csce_campaign_boot_test.cpp 4760008a92d1efa0212837385a3b8a84ae5d3c39.
Tests cover the host-only fresh creation policy, all false eligibility
combinations, checkpoint precedence, invalid markers, and prior transfer bounds.
The Windows worker fixture now exercises the fresh marker and conflicting
checkpoint rejection. Full Windows compilation, wire regressions and actual
gameplay of this version are NOT yet validated. No automatic CI request was made.

No shared introduction, automatic first checkpoint publication, unique guest
story actor or join-in-progress is implemented. Both clients still restart into
isolated profiles; an idle named lobby is required for the native handoff.
Never describe this stage as a fully synchronized story campaign. The next
stage is Shared Game Start: host checkpoint availability and coordinated guest
entry, followed by cutscene and dialogue synchronization.
