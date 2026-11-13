# App379 V3: direct raw and protected-eligible move domains

The complete V2 packet (nine payload/receipt files plus FROZEN.sha256) was
preserved and hash-verified in history/v2-ef02 before this edit. Its FROZEN is
ef02e2d415f7d5c574df65a0f00a18cd0f1400a439d58514c03faeb6f3a86893
and manifest a40e64d2dbf26cc6e8ce41eef74cc80cf451f6c3a80ade753cf803fd3f3925d7.
Root separately preserved the actual first failure, Source/ELF/raw/artifacts,
at ../App-numerical-actual-failure0; the author did not open its producer,
ELF or archive bodies.

The permitted own diagnostic log is
../C347-App-R-numerical-diagnostic-v2.log, SHA256
4bcbd4fd51a2451d492cb3bcde784561826dc8b09c7814a1ff1f47d723286c41.
Initialization succeeded with prepared/bound/counts_complete true. The raw
geometry count differs from the protection-eligible pair ordinal domain.
The diagnostic matched the complete independently enumerated eligible set
and refused its first invalid ordinal; it did not run the later prepared-H
stage or establish its numerical correctness.

Public rs_local_spr.hpp exposes separate initial/current raw and eligible
protection counters. CLOSED tests/app372/batch/test_rs_local_cut_batches.cpp,
SHA256 1b0df4a1fc14b3bd279e399b9c7c4e608e66f8edd69ec15c1ca4a3386edf685d,
checks preparation.moves against raw enumeration, separately checks protected
current_eligible_moves/counts_complete, and bounds pair_at by the eligible
domain. The independent Original peer concurred with that transport law.

Only direct() in numerical.cpp changes: initialize still runs exactly once;
its guard requires prepared/bound/counts_complete, moves==current_raw_moves,
raw>=eligible and eligible==the unchanged independent oracle.count. A labeled
diagnostic prints actual raw/eligible/independent counts, factor and batch
width. The pair loop and first-invalid sentinel use current_eligible_moves.
There is no hardcoded observed raw count or new candidate-count golden.

All independently enumerated pairs, per-pair Sankoff/Fitch totals, source-ID
order and strict ties, sweep moves_scored==oracle.count, fixtures, masks,
weights, caps, protection, helpers, prepared-H cases, resources and workspace
remain exact. The main README and all prior V2 receipts are held. No current
production or other numerical oracle changes.

numerical.patch and numerical.inverse.patch are exact deterministic diffs
between history/v2-ef02/numerical.cpp and numerical.cpp with V2/V3 labels.
Root alone installs/compiles/retries after very narrow independent V3 review.
No author native/configure/build/preprocess/probe/import/test/scorer execution,
canonical/CMake edit, commit, producer/private Source/Source-peer, ELF or
archive-body access occurred.
