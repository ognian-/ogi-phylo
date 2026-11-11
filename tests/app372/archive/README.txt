ORIGINAL App372 archive tests (external authorship; not installed or executed)

Author role: /root/app231/fold_workspace, repurposed solely as independent
original archive author. No App372/U340 producer private source, diffs,
reviews, handoffs, current logs, ELFs or runtime were inspected. No native
build, configuration, preprocessing, probing, execution or commit was run.
All authored files live under this archive directory.

Public inputs read:
  include/ogi_phylo/rs_local_spr.hpp
  include/ogi_phylo/rs_local_spr_search.hpp
  include/ogi_phylo/rs_local_spr_session.hpp
  include/ogi_phylo/rs_context.hpp
  include/ogi_phylo/rs_fold.hpp
  include/ogi_phylo/rs_tree.hpp
  include/ogi_phylo/rs_checkpoint.hpp
  include/ogi_phylo/rs_spr.hpp
  include/ogi_phylo/rs_spr_descent_session.hpp
  include/ogi_phylo/rs_spr_execution.hpp
  include/ogi_phylo/rs_locus_trajectory.hpp
  include/ogi_phylo/rs_local_contributors.hpp
  include/ogi_phylo/rs_chart_session.hpp and ordinary public graph/input/base APIs

Root-curated English contract:
  ../../App372-public-wire-contract.txt
  SHA256 d26949b39cb1976f1a1eb41d032b8c43191176bffa48a63a3ec5725a642781d6
It defines the new fields independently of producer implementation. The
integrity algorithm is FNV1a64 over the exact body, with a 24-byte trailer;
the term CRC must not be read as a CRC32C claim here.
Additional public data-only span contract:
  ../../App372-public-wire-spans.txt
  SHA256 a5fbaa86f1a2cea95fd23a630c8377c8af6d24e4eaeb247b9092e91a85d57794
It fixes Context19/Preparation44/Search392 word counts and the v2 ten-counter
tail at byte3920, independently of selected producer records or runtime.

Completed older tests/fixtures read with parent approval:
  tests/app367/closed/rs_local_spr_original_fixture.hpp
  tests/rs_local_spr_original_fixture.hpp (the selected common include)
  tests/app367/closed/rs_local_descent_original_fixture.hpp
  tests/test_rs_local_spr_multistart.cpp
  tests/test_larch3_rs_spr_session_persistence.cpp
  tests/app368/test_local_domain_archive.cpp and its completed io/fixture helpers
  tests/app365/app365_persistence.cpp and app365_fixture.hpp
The executables depend on the completed root literal topology/whole-score
transport fixture and the completed App368 legacy domain fixture. The root
literal header is byte-identical to its App367 closed copy; selecting the
root path lets pragma once cover App368's transitive include too. Those are
held test-only sources, not selected producer internals. Root should preserve
their identity alongside the public headers when recording the test build.

Files and root-only integration:
  archive_fixture.hpp: new six-local/ten-whole-leaf fixed problem and public
    independent whole-score checks over the held literal fixture.
  archive_wire.hpp: independent LE64/FNV transport, exact trailer, version and
    outer section/epoch shape cursor; independent outer v2-to-v1 conversion.
  test_rs_local_batch_archive.cpp: standalone main accepting one existing,
    empty writable artifact directory. Root compiles against ogi_phylo with
    include paths for the public include tree, repository tests and this
    archive directory. No installation is necessary.
  epoch_fixture.hpp: new 204-leaf all-A literal graph, PRIMARY202 with two
    mandatory101-leaf PLAN children; fresh moderate policy and distinct roles.
  test_rs_local_epoch_archive.cpp: standalone main with the same directory
    argument contract; use a separate directory from the session executable.

Coverage authored, not yet claimed passing:
  * B1 legacy v1/13-value header and all-zero batch diagnostics; repeat save
    bytes and restore/save bytes agree exactly within the same saved session.
  * B2..8 canonical v2/14-value headers, requested batch values and +96-byte
    conditional framing for matching fixture/prefix record geometry.
  * Direct/resumed suffixes preserve frozen WORK, RNG, starts/moves and exact
    independently rescored TOTAL/UA. A complete final local plateau is checked
    against every literal suppression/graft neighbor, not producer ranks.
  * Truncations, trailing bytes, body-integrity damage, resealed malformed
    versions/counts/batches/worker/factor/work fields and v2 diagnostic
    count10/requested/maxcuts/completed<=started tail mutations. The independent
    decoder additionally validates all specified old record count tags and
    enum/flag ranges in valid files; these positive shape checks do not claim
    a negative mutation for every old tag/enum/flag. Six saved provider-limit
    minima, cancellation, exact/one-short persistence work and byte limits.
    Provider cases lower one saved64MiB role by one byte; completed
    tests/app365/app365_persistence.cpp::refuse_restore uses this same
    direction. No larger-provider rejection is asserted from a minima rule.
  * Legacy35-word epoch in unchanged outer v2 and independently converted
    outer v1; fresh moderate37-word epoch in outer v2; valid outer v1 framing
    must reject its complete retained moderate epoch. The query section stays
    unchanged at37 words. No large search is needed to exercise this contract.
  * Resealed epoch header/policy/count/allowance malformations, transport
    damage, exact restore minima, unpublished failed restores and pure failed
    generic-session checkpoints. The max_bytes1 refusal uses a fresh pathname
    distinct from occupied malformed-input files, separating byte admission
    from the independent no-replace collision case. Files preserve the
    original source archives.

The original pre-span frozen manifest is retained as
FROZEN-before-spans.sha256 (SHA256
71916cb912e95b70ead4722cddb8a0ce25eed31c72ddfb2a3c652c778fe98dfa).
The updated decoder validates every specified old record count/enum/flag
span, checks all ten saved diagnostic values against the public prefix, and
reseals independent malformed tail count/requested/maxcuts/completed>started
cases. No producer-private byte discovery supplied these offsets. No generic
wire golden from an unrelated executed session is used as a timing or
biological oracle.

Root must review, compile and execute these originals, retain actual failures,
and independently decide qualification. This author has made no pass claim.
