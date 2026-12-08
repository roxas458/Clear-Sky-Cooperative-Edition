# CST 0.34.0 — Native Cooperative: actor lifecycle foundation

## Scope

This source update adds the native local CActor identity to the existing pose transport. It is not a replacement for the existing render-only remote players. It does not create remote CActor instances, move the original actor, change native ownership, or bind the dedicated probe to the relay. The 0.33.0 runtime gate remains unverified. Keep the four-player active limit and trusted private network restriction.

## Native source findings

At pinned OpenXRay e973013044fd9afcfa4eb214a811988d14b71a0d:
- Actor_Network.cpp implements CActor::net_Spawn/net_Destroy and a singleton g_actor/Actor() in single-player.
- Level_network_spawn.cpp assigns CurrentEntity from M_SPAWN_OBJECT_LOCAL and M_SPAWN_OBJECT_ASPLAYER. Blindly using that flag for another actor would risk replacing the current player.
- game_sv_mp.cpp has a native SpawnPlayer path using mp_actor and client ownership; game_sv_single.cpp instead creates the original A-Life simulator.
- xrServer.cpp binds a local SV_Client and clears ownership on disconnect. A real cooperative game type needs its own actor lifecycle and replication rules rather than a second independent single-player world.

## Implemented boundary

CActor receives a process-local incarnation after successful native spawn and clears it on destruction. The engine submits POSEACTOR using the new cst_pose_actor ABI; existing cst_pose_profile is retained. The server validates the pose and actor observation, binds it to the caller's connection and campaign participant (if any), and allocates an independent logical binding ID. Two engine instances can both report native ID zero without sharing a binding. Native IDs and incarnation values are client-reported evidence, not authenticated ownership or server entity IDs. Lower incarnations are rejected while a binding exists. A new incarnation/map replaces the binding. HIDE, legacy pose downgrade, disconnect and three-second observation expiry prevent stale observations from being returned. Expired records retain their last incarnation until removed/replaced.

Raw diagnostic after JOIN:

    POSEACTOR <map> <x> <y> <z> <yaw> <motion> <outfit> <faction> <alive> <native_id> <incarnation>
    ACTORREAD

ACTORREAD 1 <count> followed by pipe-separated rows containing connection, stable participant (0 for legacy session), binding, native ID, incarnation, map and alive. This is diagnostic only; not a game console command or a source of authenticated player identities.

## Validation and next gates

Unit tests exercise namespace collisions, incarnation replacement, stale observations and capacity. TCP/DLL regression tests exercise the new verb, legacy coexistence, HIDE and disconnect. They do not prove native gameplay or remote actor spawning. Windows build remains manual; test the dedicated world probe, then define a dedicated engine-side actor creation/ownership API with no M_SPAWN_OBJECT_ASPLAYER on remote replicas, native serialization and cleanup before adding gameplay mutations. Do not claim unified A-Life until actual shared world authority and event replication have been tested.
