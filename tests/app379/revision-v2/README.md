# App379 V2: full retired/restored SPR-zero checks

Root preserved the complete V1 packet before any edit at
../App-Original-source-review-finding0. The author also preserved all six V1
payloads and FROZEN.sha256 in history/v1-d320 and verified every hash.
The old FROZEN SHA256 is
d32036cbccd1fe0e4d2f92f49aef00c492ae4a3d35f6c1d83ec43c8824974550;
the old manifest SHA256 is
3ad45ca518ad9dd0f3e433faa41504c6403a8649e7e6f372cf37d823c5e71751.

The public FIRST-H contract, SHA256
18096b5679b7a42a210913703d679cc8035165987b4d820da3cb4b17efe29e62,
says fresh inspection after preparation retirement or restore has no live
diagnostic session to reconstruct. V1 checked attempted/work/H capacity zero
there, but did not explicitly zero every other live SPR field. The independent
Original peer confirmed that bounded coverage gap; this is no runtime or
producer finding.

Exactly three calls are added, without removing any existing assertion:
numerical.cpp checks spr_equal(retired.spr,{}) after publication retirement
and spr_equal(fresh.spr,{}) after fresh native restore; workspace.cpp checks
spr_equal(retired.spr,{}) after publication retirement. The already-held
fieldwise helper checks all 22 public SPR values, including batch counters,
widths/capacities, response counters and scratch gauges, against zero.
It does not compare struct padding or change the helper.

fixture.hpp, resources.cpp and the main README are byte-held. All math,
topology, masks, expected values, caps, providers, operations and other oracles
remain exact. Only numerical.cpp and workspace.cpp source changes, with
administrative manifest/FROZEN updates and these exact diff receipts.
No coverage growth beyond the explicitly granted three full-zero checks.

Deterministic source diffs from original-App379:

diff -u --label V1/numerical.cpp --label V2/numerical.cpp history/v1-d320/numerical.cpp numerical.cpp
diff -u --label V1/workspace.cpp --label V2/workspace.cpp history/v1-d320/workspace.cpp workspace.cpp

Root alone installs, builds and executes after affected independent peer review.
There has been no native/configure/build/preprocess/probe/import/test/scorer
execution, canonical/CMake/production edit, commit, private Source/Source-peer,
ELF or archive-body access by the author.
