# CST 0.37.0 — Shared Saves

## Implemented scope
Named campaigns retain a single checksummed atomic metadata file, shared_saves.cst, alongside checkpoint.cst and story_anchor.cst. Each record contains the common checkpoint revision, size and checksum, and separate observed map, position, yaw, faction, outfit code and alive flag for each connected stable participant slot. Up to three metadata revisions are retained in the same file. Existing native checkpoint history is independent; older metadata does not guarantee that the matching native save is still available. No player inventory, money, health, quest mutation or full CActor save is implemented.

The current host may explicitly capture the group only after publishing and anchoring a checkpoint. All connected participants must have a fresh native actor observation and a complete journal matching the anchor. Offline participants are not included. One atomic metadata replacement commits the group; an already captured revision cannot be overwritten. A newer native checkpoint invalidates current metadata until another capture. The existing disk envelope detects corruption; on restart the latest matching revision is checked against the native save checksum and size. Older metadata is historical only. The native checkpoint, story reference and metadata remain three separate transactions, not one atomic game save. Host attestation and observed client data do not establish the contents of the native save.

## Workflow (after manual build)
Use named campaign mode (ARCHITECTURE_032.md). Keep a backup of the closed campaign directory and separate native saves. Pause progression while coordinating the save, ensure all participants have loaded the same map, then publish the host save and anchor its journal (COOPERATIVE_CAMPAIGN_036.md). With checkpoint revision 1 as an example:

    cst_story anchor 1
    cst_story shared save 1
    cst_story shared status
    cst_story shared player
    cst_story shared history

Wait for the asynchronous console reply after each command, not just the queued message. The host-only capture checks the exact story and save revisions. If a journal or native observation is missing, resolve the mismatch and retry only after reviewing the state. Participants may read their own current saved metadata even before their new local actor has loaded; no automatic restoration or teleport is performed. Reconnecting with the same registered name resolves the same stable slot, but names are not authenticated accounts; never expose this system publicly.

Raw protocol after JOIN: SHAREDSAVE <story_revision> <checkpoint_revision>, SHAREDSAVESTATUS, SHAREDPLAYER, SHAREDSAVEHISTORY. The latter three resolve the caller's slot, not a supplied target ID. Historical entries report revision, group size and whether the caller participated. Old revisions are not automatically loaded or promoted.

## Remaining gates
Native multi-actor ownership and safe serialization/restoration are still missing. Full world/actor saves, authenticated identities, independently persisted inventories, clean shutdown, transactional checkpoint bundles and actual shared campaign gameplay remain unverified. The next menu should show the distinction between current, stale and missing metadata. Unit and TCP tests are wired into manual CI; compilation/tests were not executed here. The four-player cap and private-network restriction are unchanged.
