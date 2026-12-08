# 0.78.8 A-Life Performance (source milestone)

The offline census sort previously reconstructed identity strings in its
comparison function. Decorate each row once with its priority and key,
sort the compact descriptors, then move the rows into sorted order.
Priority remains squads, free-movement candidates, all other rows.
Equivalent keys retain input order (previously unspecified). All rows,
including duplicates, remain available for the existing ambiguity checks
and reconciliation. No changes to the row cap, graph checks, native AI,
population size, capture interval, or server protocol.

Standalone C++17 policy test (-O2 -DNDEBUG -Wall -Wextra -Werror):
4096 synthetic rows, identical stable priority/key ordering, no missing
or duplicate row IDs, duplicate identity retention, empty/singleton cases.
Baseline stable-sort comparator generated 81366 keys versus 4096 for the
new helper, a 94.97% reduction in key calls in this fixture. This is not
a CPU-time or FPS benchmark and uses stable_sort as the reference rather
than measuring the complete original engine implementation. New temporary
descriptor and row vectors consume additional O(N) memory during sorting.

Full generated-source preflight, Windows engine compilation and in-game
profiling remain pending. No automatic Windows build was dispatched.
Package identity stays 0.78.0 until an approved release build.
