# CSCE 0.79.9 — Native Build & Compatibility Validation

The first full native Windows validation after the repository restructure and CSCE rename. This is an experimental source candidate, not a certified release. The package version stays 0.79.0 until the native build and playtest are verified.

## Automated acceptance
- Restore all 185 tracked OpenXRay replacements over the pinned upstream revision.
- Check historical path translation, source inventory and runtime guide availability.
- Preserve all 70 pre-rebranding C ABI declarations, including symbols looked up by the engine.
- Build Debug and Release network/launcher components and resolve every legacy bridge export in each DLL.
- Run all registered Windows CTest and existing wire regressions.
- Compile patched OpenXRay x64, verify the engine frame-hook marker and hash, verify the packaged bridge exports and launcher self-test.
- Package and check the experimental ZIP, including file hashes and the private-data exclusions.

## Manual acceptance (not performed by CI)
Install one matching engine and CSCE binary set into a separate copy of the legitimate game. Keep existing game resources and back up saves. Use the Cooperative menu and two participants. Verify host and guest appearance, movement animation, NPC behavior, checkpoint loading/reconnection, campaign progress and performance. Do not mix legacy executables with the renamed engine. Legacy ABI, environment and persisted data identifiers remain deliberate compatibility exceptions. Actual compatibility of old saves requires an in-game test.

The build request is explicit. No release or gameplay success is implied by a source-only validation or a queued job.
