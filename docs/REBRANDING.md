# CSCE 0.79.8 — Complete CSCE Rebranding

The source migration renames CST-prefixed C++ source/header filenames, CMake targets, native executable and DLL filenames, Python tool filenames, namespace declarations and qualified references, the package manifest and visible diagnostic prefixes. The package stays an experimental 0.79.0 runtime candidate until the next validated version.

Compatibility exceptions are deliberate: legacy `cst_*` DLL exports (C ABI), environment variables `CST_*`, console commands, existing saved-game/profile/campaign paths, serialization identifiers, game resource paths and historic migration records are retained. The new engine and renamed binaries must be installed as one matching set; this is not a promise that older executable files can be mixed with a new engine. Historical documents may refer to previous names. New source paths are mapped from the original audit in `migration/csce-path-map.json`.

A one-time automated migration validates Python syntax, package verification, legacy integration patch fixture, alpha launcher fixture, CMake configuration and five focused standalone regressions before committing the renamed tree. Full Windows engine compilation and in-game acceptance are still required.

Publication completed after the source migration and five focused C++ tests passed. The native Windows workflow was updated separately through the repository connector because the Actions token cannot modify workflows. Full Windows compilation is not yet validated.
