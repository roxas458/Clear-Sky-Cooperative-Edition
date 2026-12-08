# Clear Sky Together 0.65.1 — Shared Game Start

This is an experimental host-led first-checkpoint flow, not shared cutscenes.

## Flow

1. Create a fresh named campaign in the Cooperative menu. Both host and guests
   ready up and request Enter game in the released lobby.
2. The host starts the original story using the authorized 0.65.0 startup plan.
   Each approved guest with no published checkpoint stays in the original lobby
   and sees Waiting for host first save. Do not start a separate new game.
3. After the host reaches a stable location, make a manually named save
   (for example, console command `save cst_start`). The native save request
   records a short-lived intent. After the engine writes and closes the matching
   save file, CST queues FIRSTCHECKPOINT through the existing bridge if connected.
   No automatic saving during cutscenes is introduced.
4. The server accepts first-only START/PUT/COMMIT from the current host of a
   named campaign only while no committed checkpoint exists. The original
   manual CHECKPOINT protocol and history remain available.
5. The guest polls PREPLAN on the same approved control connection, downloads
   the published checkpoint via PREGET, validates and installs it under the
   target profile lock, then seals its admission with PRESEAL before closing the
   original game. Existing native loading opens that exact shared save.
   No second lobby is required in this intended path.

## Limits and failure handling

Guest wait is limited to nine minutes in the client, with a ten-minute hard
reservation on the server and existing transfer time limits. Polling does not
renew that hard deadline. The original room release timeout is unchanged.
Waiting reservations cannot be consumed by gameplay JOIN until sealed and
are removed on disconnect before sealing. Sealing returns to the ordinary
120-second admission duration. Closing the lobby cancels waiting.
If the host is not connected when the save completes, make another named save.
If an accepted upload fails, use the existing manual publish command; this
one-shot auto-publication deliberately does not retry blindly or replace a
committed save. Keep the host running while guests load. All participants must
use matching builds and disposable profiles on a trusted LAN.

The original storyline is not synchronized, the host and guest actors are
not distinct persistent story characters, and the host may progress past the
first checkpoint before the guest loads. Technical restart remains. No
join-in-progress for unapproved players, automatic cutscene detection or
automatic first save creation is provided.

## Verification

The portable C++17 first-save intent test was compiled and executed locally
with -Wall -Wextra -Werror -pedantic -O2: PASS. Tested git blob hashes:
75be669b5104279aed192b915f56a267001429f3 (header),
9f86a20ab62a0aacae71dbd37b4b5da9bc056eeb (test).
The control room regression now covers long waits, exact connection ownership
and sealed admission. The TCP scenario covers a host publishing the initial
save and an already approved guest receiving it and joining, refusal before
sealing, refusal of guest publication, and refusal to replace the first save.
Those regressions, Windows compilation, and real Clear Sky gameplay have
not yet been verified for 0.65.1. No automatic CI request was made.
