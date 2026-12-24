# Compiler 1 shared corpus

Each `.hosc` file and matching `.expected` file is part of the initial
Stage 0/Compiler 1 compatibility corpus. `hosc_self_hosting_corpus` currently
runs these fixtures through Stage 0. Compiler 1 must run the same fixtures and
produce byte-identical stdout before the supported subset is expanded.

Add negative fixtures as paired `.hosc` and `.diagnostic` files when Compiler 1
has a stable diagnostic format. Do not broaden the corpus by silently changing
the meaning of an existing fixture.
