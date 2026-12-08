# CST 0.75.2 — Native NPC Activity Synchronization

Expands stationary visual motion families to music (guitar, harmonica, accordion), meals, conversation, gestures and ordinary chores. Only actual native script/global clips observed on the host, resolvable on the matching guest model, with compatible cycle/transition definitions, are candidates. Names are bounded and checked, moving, combat, FX and root-motion definitions remain excluded. The existing R/T metadata and phase lease are reused.

A separate two-snapshot visual-only path permits the host script-control bit alone, with exact unique identity/model/profile, matching squad, stationary and aligned local NPC, and no protected local state. It does NOT admit scripted NPCs into health or movement authority. This visual path never invokes script callbacks, creates props, alters inventory, transfers dialogue or executes an activity. Local script queues take precedence. New logs identify applied clips and visual grant counts.

Known limitations: installed Clear Sky asset motion names are unverified; clips with nonmatching names, movement controllers, root motion or local scripts may be skipped. Guitar/harmonica models and audio, food objects, head/torso-only conversations, patrol goals and real NPC activity/script/quest ownership are not implemented here. Use matching versions on both machines. No build requested; last confirmed gameplay remains 0.74.7.

After explicit build: compare ordinary NPCs at a campfire and NPCs with music/meal/gesture clips, check logs for clip names and activity_visual, interrupt via dialogue, move away, change map, disconnect and check native control. Test missing clips, mismatched identity, duplicate names and protected story actors. Full Windows build and gameplay pending.
