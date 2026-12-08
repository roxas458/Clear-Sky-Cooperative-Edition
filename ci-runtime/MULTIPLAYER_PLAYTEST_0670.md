# CST 0.67.0 — Multiplayer Playtesting (preparation)

Status: NOT RELEASED. This is the manual acceptance protocol for the 0.66.0
Windows candidate, not an engine version bump or proof of gameplay.
Historical failed Build 50 (not the current candidate): https://github.com/roxas458/Clear-Sky-Together/actions/runs/47253577133
Historical candidate: 0aada4a63c835d0e641e79733681b2e777e765a8.
Global stabilization source baseline: 78cb6031753e9543eb4ac7583b0643de441db459.
No build, source-generation workflow, compiler, CTest, TCP integration test or game test was started for that baseline.
Only begin the game tests after successful compilation, regressions and
package verification. Use the actual artifact from that run, not a prior ZIP.
If CI fails, record its failed step and stop before game testing.

## Setup

Use matching legal Clear Sky installations, disposable separate profiles,
a trusted LAN and two participants with distinct names. Back up saves and
configuration. Record package filename, candidate SHA, base game version,
host/client machine, game settings and scenario start/end. Keep the host
running during guest admission. Start with a new named campaign, and use
a second throwaway campaign for isolation tests. Follow ALPHA_TEST_GUIDE.md,
SHARED_WORLD_GUIDE.md and the 0.65.x feature notes.

## Acceptance matrix

| ID | Scenario | Expected observation |
| --- | --- | --- |
| MP01 | Solo baseline | Original menu, new game and existing disposable solo save still work. |
| MP02 | Named lobby | Both players appear, ready status agrees, designated host starts; no duplicate seats. |
| MP03 | First checkpoint | Guest waits in lobby while host completes original intro; host manually saves cst_start in a stable location; guest receives and loads that checkpoint. |
| MP04 | Player presence | Both connections remain online on the same map; compare movement, remote position and visible player lifecycle, record any mismatch. |
| MP05 | NPC and environment | Compare a nearby NPC, squad, ordinary object, weather and time observations on both peers; record all differences rather than assuming convergence. |
| MP06 | Cutscene and dialogue | Observe host camera preview and dialogue snapshots, then close dialogue; stale observations disappear. Do not expect remote script execution. |
| MP07 | Quest journal | Run cst_story progress on both peers before and after a normal host quest change. Divergent or unavailable guest journals must not count as shared completion. |
| MP08 | Shared checkpoint recovery | Publish a fresh stable save; follow documented checkpoint transfer and recovery; verify selected revision and profile isolation. |
| MP09 | Level transition | Move through a normal map transition with both participants; compare reported map, presence and journal once loaded. |
| MP10 | Continue campaign | Save and exit normally, restart the same named campaign; verify the selected checkpoint, then verify the second campaign did not inherit it. |
| MP11 | Late join | With host online and a stable published checkpoint, guest uses Join by IP and Enter game; guest loads selected save without restarting host. |
| MP12 | Cancel and retry | Cancel late admission before sealing, retry, and separately let an unsealed reservation expire; no permanent reserved seat. |
| MP13 | Revision/host change | In separate runs, publish a newer checkpoint during guest preparation or disconnect host; the stale attempt aborts, and a fresh eligible attempt can proceed. |
| MP14 | Disconnect and solo return | Exit normally, check player removal and reusable capacity, then return to the original solo profile using documented menu flow. |
| MP15 | Extended session | Run a normal session for at least 30 minutes, recording crashes, visible divergence, responsiveness and logs. Repeat MP03–MP14 with three players only after the two-player run. |

## Additional Global Stabilization checks

The latest static review matched nine direct overlay anchors in the actor
registry, unified A-Life registry and world archive headers. This was a
limited text-replay check, not execution of all Python overlays. The
pinned OpenXRay camera, inventory and condition method declarations were
also inspected. All remaining integration and compilation checks are
NOT RUN.

| ID | Scenario | Expected observation |
| --- | --- | --- |
| GS01 | Manual source-only preflight | Run existing workflow with source_only=true only after explicit approval; all overlays generate sources without missing anchors. |
| GS02 | Build and test | Explicitly approved build: Debug CTest, TCP protocol tests, Release packaging and patched OpenXRay compilation pass. |
| GS03 | Player lifecycle | Hide/unload/rejoin a participant and switch lobbies; no old body, accessory, focus row or inventory acknowledgement survives the identity change. |
| GS04 | Inventory observations | Change a native item or outfit; repeated observations do not create items. Incomplete snapshots remain partial. |
| GS05 | Snapshot delta integrity | Test identical replies, small changes, deleted suffix, mismatched baseline, damaged payload, legacy negotiation and reconnection. Malformed delta must not become an accepted observation. |
| GS06 | NPC/A-Life | Compare actual identities and appearances, squad affiliation, and sampled versus complete population. No claim of destruction or ownership based on missing rows. |
| GS07 | Faction and quest state | Compare native faction IDs, tasks, flags and campaign HUD during normal play, map change and host replacement. No forced reward or callback replay. |
| GS08 | Character archive | Authorized participant, changed checkpoint, restart, other profile and corrupt record; no unauthorized overwrite or item restoration. |
| GS09 | Traffic measurement | Compare matching scenarios with legacy and negotiated optimization; report application bytes, pose RPC time and any visual regression. |
| GS10 | Original game regression | Native menu, solo launch, independent save/profile, normal exit and reconnect still work without manual console setup. |

GS01–GS10 are NOT RUN. The character archive is an observation associated
with a checkpoint revision, not a byte-exact actor save. Remote player
objects are not full independent CActor instances; native AI recognition,
centralized A-Life, native inventory transfer, quest execution and player
restoration still require integration. No release certification is implied.

## 0.73.0 pre-testing source milestone

Source baseline after the latest corrections: 3d473d16c6eb68d644ceb428928513b5f19b9dc1.
The distributed package version remains 0.66.0 until source generation,
compilation and packaging are verified. No build marker or workflow was
triggered. Nine direct header-edit anchors matched in a limited textual
replay (7 actor registry, 1 unified A-Life, 1 world archive).
OpenXRay's pinned Render.h declares add_Visual with a mutable Fmatrix&
parameter; attachment iteration now preserves that type. Full generated
source compatibility is not established by this check.

Recommended order after explicit approval:
1. Manual source_only=true workflow. Fix every missing/duplicate anchor.
2. Debug CST compile and CTest, followed by TCP integration checks.
3. Patched OpenXRay compile, package verification and artifact inspection.
4. Two separate profiles on two computers: host creates a new campaign,
   guest joins via the in-game Cooperative menu. Keep the original saves.
5. Verify name/model, player markers, movement and reconnect first; then
   compare NPC appearance and locomotion, doors, inventory observations,
   checkpoints and quest journals. Repeat with a previously saved campaign.

Additional checks for milestones 0.67–0.72 (all NOT RUN):
- Exact peer identity, level scope retirement, retry budget and animation
  continuity; no old body or attachment after reconnect.
- Monotonic A-Life revisions and alias exclusion; missing rows are not deaths.
- NPC locomotion agreement; moving gait at near-zero speed is not an idle grant.
- Native inventory changes, reused IDs, expired door confirmation and object
  reservation exclusivity; no inferred ownership transfers.
- Checkpoint fingerprint mismatch, legacy unverified character records,
  disk failure, restart and malformed archive handling.
- Automatic journal archival at successful checkpoint commit when host
  observations are fresh and complete. Compare saved/current observations;
  absent or stale archive must not block native checkpoint publication.
- Check native-menu defaults, with no console setup. Experimental quest
  completion gate remains disabled; do not certify unsupported restoration,
  reward replay, native transfers or a fully centralized AI.

## Result record (one per scenario)

- ID:
- Build/run and SHA:
- Participants and profile names (aliases only):
- Steps and checkpoint revision, if relevant:
- Expected:
- Actual:
- Result: PASS / FAIL / BLOCKED / NOT RUN
- Host and guest log excerpts, timestamps, and screenshot references:
- Reproducibility (attempts / failures):

Keep original logs locally; redact IP addresses, personal paths and any
credentials before sharing. Capture both engine logs and relevant
cst_profiles/service_logs/ files. Save crash logs before retrying.

## Release gate

All MP01–MP15 start NOT RUN. PASS requires real gameplay evidence, not
an isolated model or TCP test. Any crash, save corruption, persistent
reservation, unintended profile write or failed initial admission blocks
the next distribution candidate. Record other divergence explicitly;
do not promote experimental capabilities to stable without evidence.
A green CI run alone is insufficient. Shared introduction, independent
persistent guest story actor, native quest-state merge and exact live-world
cloning are not implemented/certified by this candidate. No build request
or runtime source change is made by this protocol.
