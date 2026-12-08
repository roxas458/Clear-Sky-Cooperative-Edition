# CST 0.65.3 — Shared Dialogue

The original Clear Sky talk window captures conversation opening, the latest
displayed localization key, speaker classification and the host's explicitly
selected response identifiers. Closing the window or switching to trade or
upgrade clears the capture. The existing game dialogue and script actions
are unchanged.

Only the joined gameplay host can publish DIALOGUE. Same-map peers can read
DIALOGUEREAD; the server rejects invalid, conflicting and older snapshots.
The five-second observation lease and bridge session generation prevent
indefinite stale state. The campaign panel displays the conversation status;
guest game logs/console display the latest observed localization key using
their local string table and show the selected dialogue/response IDs.

This is read-only latest-state observation, not a complete conversation
transcript or synchronized voice playback. Updates are sampled at a nominal
1.2-second interval; rapid or dynamically generated lines can be missed.
Only bounded localization identifiers are sent. The native speaker-name
comparison can be ambiguous for identical names; NPC object ID is a host
identifier, not proof of guest object identity. Choices are not applied on
guests, and no quests, rewards, or scripts are remotely executed. Guests
still in the first-checkpoint lobby cannot receive gameplay dialogue.

Validation: exact Git blobs b8c78899078153f8848bd07dd95fdbfbe929ad29
(header), 2438c44d9f91bcf60bb83fdda104f557d7c8302d (test) were copied,
hash-verified and compiled locally using g++ C++17 with -Wall -Wextra
-Werror -pedantic -O2. The model test passed. The loopback server regression
is registered for manual Windows CI; it has not been executed. Native
Windows compilation and real gameplay are not yet verified.

After a successful build, join a shared campaign checkpoint on the same
map with two disposable profiles. Talk to an original NPC on the host,
select a response, check the guest console/log and campaign panel, then
close the dialogue and verify that the state clears. Repeat on different
maps and after disconnect. Do not treat this as shared quest progression.
