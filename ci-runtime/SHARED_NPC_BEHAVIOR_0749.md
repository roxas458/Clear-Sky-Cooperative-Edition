# CST 0.74.9 — Shared NPC Behavior

Observed in Build 74: matched NPC display names agree, but resting and walking can diverge; a guest conversation stops the guest NPC only.

Candidate changes:
- Ordinary NPCs with two confirmed stationary host observations and aligned positions can use native idle even if the route near the actor is unavailable. Existing protection for story, script, combat, trade and animation-controlled objects remains.
- Guest native dialogue capture sends a separate, map-scoped temporary interaction request, translating the guest native ID to the unique matching host census ID plus native name and section. The host rechecks identity and native movement guards, routes to the NPC's current graph vertex, marks it busy, and holds it once stopped. A short server lease expires on close or lost updates; host-local dialogue takes precedence. Only one guest interaction lease per host at a time in this candidate.
- No remote dialogue choices, scripted animations, quest execution, forced transforms or save changes. The guest's native conversation is still local, so exclusivity is best effort; simultaneous guest UI opens are not prevented by this phase. Other clients may still display divergent movement during a conversation.
- Campfire sitting, sleeping and arbitrary Lua/smart-terrain action replication remain unresolved.

After explicit build: test two clients on disposable profiles. Check aligned ordinary NPC rest, guest talking to walking ordinary NPC, release after closing, host-local dialogue priority, wrong-map and disconnect expiry. Check name matching and 0.74.7 shutdown regression. Full Windows compile and gameplay validation pending. No build requested.
