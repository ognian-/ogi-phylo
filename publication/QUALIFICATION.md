# Native Larch3 publication qualification

17 December 2026 · [CLI guide](../README.production.md) · [Export](README.md) · [Benchmark](benchmark.md) · [Run archive](../../ogi-phylo-results/larch3-production.sDVamcbc/)

The production build passed its standalone checks. It verified all 19
historical receipts and retained all 11 historical intervals when given
their evidence. **The fresh runs did not meet the full frontier gate.**
Keep publication on hold if the release must recover every result from
a single founder without access to earlier work.

The publication candidate is research revision `a4ee927c`. The official main
revision used for comparison is `6182c007`. The PLAN-path change on the
other public branch is outside this comparison. Both public worktrees were
left alone. Before an official update, review any upstream changes, reconcile
them in the research checkout and repeat the export checks.

## Scope of the candidate

| Phase | Included behavior | What was tested |
|---|---|---|
| P0 | Opt-in `LARCH3_PRODUCTION` profile, reviewed manifest, guarded dry run and incremental sync | A temporary Git clone after sync equaled the clean export. The standalone build consumed the 393 native source and header paths in the manifest. |
| P1 | `certify`, `verify` and `certify --resume`, source and witness checks, optional plan pins, bounded verification and publication | Replayed 18 d-series endpoints and the separate Startmat receipt under `PATH=/nonexistent`. The tests also exercised altered inputs, insufficient budgets and torn proofs. |
| P2 | Adaptive SPR, grammar enrichment, named-clade donor exchange, indexed repair and K32 reconnection | Measured fresh founders separately from the warm d4 DAG and two prepared Startmat donors. |
| P3 | Native constraint generation, projection pricing, packing refits, cuts, rounded candidate points, separation and integer box splitting | A structural fixture improved from 38 to 40. Another fixture required a complete version 6 split proof to reach 62 from 61. The checker rejected missing and weakened leaves. |
| P4 | `solve`, `verify --solution`, optional prior evidence, price guidance, time and work allocation, separate endpoint owners | Recomputed named observations, reference and literal scores. Replayed both proof owners and regenerated the canonical solution summary. |

Reproduce the production target inside the research checkout with local
dependencies as follows. The ordinary research profile continues to expose
the experimental commands.

~~~sh
cmake -S . -B /tmp/larch3-production -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER="$HOME/install/gcc-trunk/bin/g++-trunk" \
  -DLARCH3_PRODUCTION=ON -DBUILD_TESTING=ON -DLARCH3_FETCH_CKIT=OFF \
  -DLARCH3_LIBOGI_SOURCE="$HOME/github/public/libogi" \
  -DLARCH3_CKIT_SOURCE="$HOME/github/public/ckit"
cmake --build /tmp/larch3-production --parallel 4
ctest --test-dir /tmp/larch3-production --output-on-failure
~~~

The [standalone installation](../../ogi-phylo-results/larch3-production.sDVamcbc/qualified/install/)
used GCC 17 with reflection, public libogi `35fb1a5` and Ckit `1719a57`.
It passed all 45 production tests, the installed REPL smoke test and the
ELF audit. The build used local dependency sources with Python package
discovery disabled. A [second standalone build](../../ogi-phylo-results/larch3-production.sDVamcbc/bootstrap.sh)
exercised the nested Ckit and libogi bootstrap with their pinned Git
revisions fetched from local mirrors. The network transport remains
untested. The only dynamic dependency was `libc.so` on this musl host.
The research profile
passed 59 native tests. A separate legacy compatibility build passed
121 tests, including optional Python tests that stay in the research repo.
The in-tree build and both standalone builds produced the same executable
with SHA-256
`6c2b12347aaebc60d1da3b68ca9860fda9eb5c6b082f6e9f8431b3804df12cee`.

The 407-file export includes both license notices. A dry run against the
reviewed upstream has 129 additions, 53 modifications and four explicit
retirements. The production executable omits the experimental joint and
companion commands. The research-only controls and benchmark archives stay
outside the snapshot.

The [source archive](../../ogi-phylo-results/larch3-production.sDVamcbc/larch3-native-source.tar.gz)
and [Linux x86-64 musl package](../../ogi-phylo-results/larch3-production.sDVamcbc/larch3-native-linux-musl.tar.gz)
have [SHA-256 checksums](../../ogi-phylo-results/larch3-production.sDVamcbc/packages.sha256).
After extraction both trees matched the originals byte for byte. The
unpacked executable replayed the fresh d2 solution with no programs on
its search path.

## Reading the scores

The [historical register](../docs/atg/horizons_intervals.tsv) supplies the
strict comparison targets. Each endpoint refers to the same fixed-reference
unit-change problem on named observations. Two different receipts can own
the highest lower bound and the lowest upper bound.

The fresh trials used one search worker and 4096 MiB per process. Each
d-series call received 90 seconds, 12 billion production units and 24 billion
verification units. Startmat received 300 seconds and 120 billion units on
each meter. These are bounded qualification runs on a shared machine.
CPU frequency varied and multiple trials ran at once. The figures establish
attainment in the recorded trials. They do not measure throughput or
establish which policy wins at equal cost.

The [d-series runs](../../ogi-phylo-results/larch3-production.sDVamcbc/cold/metrics.tsv)
use the [original founders](benchmark-founders.tsv) with no donors,
winning prices, recipes, input proof or prior solution. Each run was
reopened in a new process. Search, proof, replay, memory and elapsed costs
are recorded separately. The [checkpoint runs](../../ogi-phylo-results/larch3-production.sDVamcbc/resumed/metrics.tsv)
used `--refine --prior` with the historical lower receipt and the source of
the best tree. They test retention and evidence handoff.

| Input | Fresh solve LB | Fresh tree | Separate proof LB | Historical LB | Historical tree |
|---|---:|---:|---:|---:|---:|
| d1 | 10,870 | 11,875 | 10,966 | 11,015 | 11,870 |
| d2 | 493 | 493 | — | 493 | 493 |
| d3 | 7,750 | 9,369 | 7,779 | 7,938 | 9,364 |
| d4 | 9,230 | 14,245 | 10,924 | 11,044 | 14,227 |
| d5 | 392 | 392 | — | 392 | 392 |
| d6 | 847 | 853 | 851 | 853 | 853 |
| d7 | 4,202 | 4,247 | 4,206 | 4,247 | 4,247 |
| d8 | 2,212 | 2,217 | 2,217 | 2,217 | 2,217 |
| d9 | 1,770 | 1,770 | — | 1,770 | 1,770 |
| d10 | 608 | 629 | 604 | 628 | 629 |
| Startmat | 52,243 | 59,641 | 52,783 | 52,783 | 59,406 |

The [short d-series campaign](../../ogi-phylo-results/larch3-production.sDVamcbc/cold/gates.tsv)
matched seven of ten best trees and proved optimality on d2, d5 and d9.
The [large trial](../../ogi-phylo-results/larch3-production.sDVamcbc/cold-large/metrics.tsv)
improved Startmat from 59,946 to 59,641. All d-series trees have UA 0.
The fresh Startmat tree has UA 1. The initial proof ran out of budget on
d4 and Startmat, which continued without guidance. On d1 the controller
retained the stronger initial evidence alongside the new tree.

The [separate proof trials](../../ogi-phylo-results/larch3-production.sDVamcbc/extend.log)
started a new `certify` on each still-open d-series witness with 186 seconds,
60 billion work units and 120 billion verification units. Each result was
replayed independently. This closed d8. The restart on d10 returned 604,
so 608 remained the stronger of those two certificates. A dash means the
original solve had already proved optimality.

The [separate Startmat proof](../../ogi-phylo-results/larch3-production.sDVamcbc/extend/Startmat.checked)
used the original 59,946 founder with UA 2 and `certify --no-improve`,
360 seconds and 120 billion units per meter. It reproduced 52,783 in
146 seconds with 18.01 billion production units. This exceeds the default
solve allowance of 12 billion. It provides a way to recover the historical
floor without a plan, donor or previous certificate.

## Follow-up experiments on the installed binary

The [first continuations](../../ogi-phylo-results/larch3-production.sDVamcbc/continue.sh)
ran `certify --resume` with 230 seconds and 96 billion production units
apiece. They used the best of the short solve and separate proof for each
input. A [second pass](../../ogi-phylo-results/larch3-production.sDVamcbc/second.sh)
allowed 170 seconds and 96 billion units on d6 and d10. Each continuation
had its own 120-billion-unit verification allowance. The extra passes
received no historical evidence.

| Input | LB supplied | LB after one continuation | LB after two | Historical LB |
|---|---:|---:|---:|---:|
| d6 | 851 | 852 | 852 | 853 |
| d7 | 4,206 | 4,207 | — | 4,247 |
| d10 | 608 | 610 | 610 | 628 |

The [per-pass measurements](../../ogi-phylo-results/larch3-production.sDVamcbc/followup.tsv)
include both verification costs. Each continuation checked its input proof
hash. The second pass retained both receipts byte for byte. On d10 it
explored 101 branch nodes and closed 38 leaves before stopping. The
incomplete tree earned no increase. A future improvement would preserve
the verified parent packing and save unfinished branch work separately
so another pass can resume the open cases.

The [Startmat combination](../../ogi-phylo-results/larch3-production.sDVamcbc/composed.checked)
used `solve --refine --prior` to join the fresh 59,641 witness and the
independently generated 52,783 proof. After a separate replay this gave
52,783–59,641, still 235 above the best known tree. The
[command](../../ogi-phylo-results/larch3-production.sDVamcbc/compose.sh)
had a separate 240-second allowance. The historical witness and proof
were absent throughout this sequence.

Three tree scores in the short campaign fell short of the historical
targets. I [reran those three founders](../../ogi-phylo-results/larch3-production.sDVamcbc/defaults/metrics.tsv)
with the shipped four-worker, 420-second solve settings. Each invocation
started again from the same original input.

| Input | Default solve LB | Default tree | Points above best tree |
|---|---:|---:|---:|
| d1 | 10,911 | 11,870 | 0 |
| d3 | 7,750 | 9,364 | 0 |
| d4 | 10,497 | 14,233 | 6 |

Across the two founder campaigns the installed optimizer matched nine of
ten d-series tree targets. Only three of the ten received the longer
budget. The default runs, the additional proof passes and the warm runs
all have separate records. The strict gate failed on both fresh campaigns.
No historical record was exceeded.

## Warm construction

* [The d4 DAG](../../ogi-phylo-results/larch3-production.sDVamcbc/warm/warm-d4/run/RESULT.json)
  went from 14,229 through 14,228 to 14,227. A third pass found no strict gain.
  The three passes used 104,248,763 units. A separate 24-million-unit
  certification on the original DAG and new witness proved 3,455–14,227.
  The 11,044 floor belongs to a different proof.
* [The two Startmat donors](../../ogi-phylo-results/larch3-production.sDVamcbc/donors/RESULT.json)
  each started at 59,408. Compact exchange produced 59,407 and indexed path
  repair reached 59,406 with UA 1. This took 86.95 seconds and reproduced
  the historical witness byte for byte with SPR and TBR disabled.
  The installed checker replayed the historical v4 proof against that
  witness. The donor run earned the tree score.

## Development evidence

Development runs used earlier binaries, inputs and budgets. The installed
binary [rechecked these receipts](../../ogi-phylo-results/larch3-production.sDVamcbc/recheck/rows.tsv).
They stay outside the cold comparison above.

* Four-worker cold optimization reached 9,364 on d3 and 14,235 on d4.
  The two fresh certificates checked those upper endpoints. Different
  timing and optimizer versions prevent a direct worker-count comparison.
* Longer certification from fixed inputs produced 10,973 on d1, 7,804
  on d3, 10,957 on d4 and 851 on d6. On d3, the packing improved the
  7,793 starter by 11. In a [fixed-packing ablation](../../ogi-phylo-results/larch3-production.sDVamcbc/projection-d3/star.md),
  removing projection support lost nine points and replacing just four
  triangle cuts with their ordinary half-weight components lost two. These
  are dependencies of a particular proof. Refitting could redistribute its
  payments.
* [Native continuation](../../ogi-phylo-results/larch3-production.sDVamcbc/resume/README.md)
  raised d2 from 484 to 493, d6 from 848 to 849 and d8 from 2,215 to
  2,217. The d8 proof owner had an upper endpoint of 2,311. A different
  owner supplies the 2,217 tree. Both resource controls retained the
  exact bytes of the earlier proof.
* [Integer branching](../../ogi-phylo-results/larch3-production.sDVamcbc/branch-d10/README.md)
  on d10 exhausted its budget at 610 and 611 in two development runs.
  Both retained their version 5 packings. The historical 628 proof uses a
  much stronger starting bank and a complete version 6 split tree.

## Reproduction and limits

The archive has [the installed campaign commands](../../ogi-phylo-results/larch3-production.sDVamcbc/installed.sh),
[the donor command](../../ogi-phylo-results/larch3-production.sDVamcbc/reproduce-donors.sh)
and [additional certification commands](../../ogi-phylo-results/larch3-production.sDVamcbc/extend.sh).
It also includes [the Startmat proof command](../../ogi-phylo-results/larch3-production.sDVamcbc/extend/Startmat.cmd)
and [the longer founder commands](../../ogi-phylo-results/larch3-production.sDVamcbc/defaults.sh).
Use new output directories when repeating the trials. The verified historical
rows, checkpoint rows and warm trials can never raise the fresh score in the
[benchmark gate](bench-gates.awk). A nonzero fresh difference remains visible
even when every file verifies. `--require-frontier` makes any fresh miss a
failed run.

The earlier 60-second pilot exhausted time during final Startmat readback.
The optimizer now budgets publication using its measured input cost and the
solver reserves additional time to check the founder. The longer Startmat
trial does not demonstrate that 60 seconds suffices. Failure to form a
verified interval is still possible at a small budget.

The steering policy is a staged controller. It first checks a prior or
computes a small probe, can skip search on a checked optimum, and uses
original-site prices and residuals to prioritize proposals. It reserves
more certification time for small gaps and costly inputs. The proof always
uses the original observation problem. A heuristic score, a chart minimum or
a partially explored split tree cannot raise the reported global floor.
This campaign has no matched unsteered control, so it cannot establish that
guidance caused any score gain.
