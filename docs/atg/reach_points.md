# Native modular separation on d1

**A native two-pass refit reaches 11,015 from a 17,750-row checkpoint priced at 11,014.** This matches the strongest prior all-topology receipt. The upper endpoint remains 11,870 and the open gap is 855. Starting from the same data but installing a particular simplex basis stopped at 11,014. [Checked receipt](../../../ogi-phylo-results/atg-reach.AOhb4FEy/points/joint-w16/proof.txt) and [input observations](../../../ogi-phylo-results/atg-reach.AOhb4FEy/points/joint-w16/source.pb).

## Native path

The `joint --widen-counter` command now accepts `--modular PASSES LIMIT` with `--bank-out`. Use 1 through 16 passes and 1 through 200 cuts per pass. The option follows any warm restart and precedes any projection separation. It runs even at zero ordinary widening rounds or when all supplied integral points are stale.

The [existing elimination](../../src/topology_certify_wide_cuts.cpp) already searched moduli 2, 3, 5 and 7 inside combined widening. The new [standalone path](../../src/topology_certify_round.cpp) alternates sparse admissions and refitting. Each pass considers only primitive ingredients, giving priority to tight rows and sparse support at positive LP coordinates. After elimination, it restores every original coordinate, including any zero-price signed occurrence coefficients, before checking the gap and suppressing duplicate images. The shortlist holds at most 50 entries per prime.

When the total limit binds we rerank across primes. For a recipe of length \(n\), let \(p\) count ingredients paid in the current selection, either directly or via an existing cut. Let \(f\) count ingredients unused in this batch so far. The score is

\[
\frac{\text{violated gap}}{8+n}(1+p/n)(1+f/n).
\]

The constant eight is an exploratory choice. The two factors give some preference to paid support and to different ingredients across the batch. Neither is required. All schedule decisions use advisory prices. The exact integer arithmetic reconstructs each selected row from its primitive ingredients and a failed append restores the lengths of both the recipe and the numerical bank. The caller refits before pricing the next batch. If projection separation is enabled in the same pass, the two families see the same LP prices. The verified v5 receipt is independent of every discovery input.

## Matched trials

The [input](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/joint/bank.txt) contains 17,164 primitive inequalities and 586 previously checked cuts. It is the merged checkpoint just before the last 11 cuts in the [earlier d1 experiment](resume_points.md). The saved pricing slate was fitted to those 17,750 rows independently of the final cuts. The earlier projections, initial prices and support are offline inputs. The following workload counts include native discovery, internal verification and writing. They exclude preparing the restart and the separate replay.

| Restart | Pass limit | Cuts per pass | Retained | Terms | Last checked fractional charge before residual | Endpoint | Native work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Rational masses | 0 | — | 0 | 0 | 11013.80591462 | 11,014 | 2,455,465,521 |
| Rational masses | 2 | 1 | 2 | 9 | 11013.86956724 | 11,014 | 5,447,065,840 |
| Rational masses | 2 | 16 | 32 | 203 | 11014.04445994 | **11,015** | 6,187,039,786 |
| Rational masses | 2 | 200 | 400 | 8,878 | 11014.10985111 | **11,015** | 7,213,467,719 |
| Installed basis | 2 | 16 | 32 | 258 | 11013.91461212 | 11,014 | 21,424,614,639 |

Both restart forms reconstruct the same initial rational charge, 2995528148153/271979384. The exact residual on the initial slate is 70089042/1631876304. The mass-only arms reached their numerical stopping criterion on every solve. In the installed-basis arm one of the three solves hit the pivot limit. It generated a different portfolio with more terms. At 16 admissions per pass the native charge crosses 11,014 with about 14% less work than at 200. This is one matched comparison. The raw charge improves further in the broad arm. The budget of one failed to cross the threshold.

On the [already extended bank](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/bank.txt) the starting charge already gives 11,015. Two modular passes with cap 32 and a basis restart retained 64 cuts and gave 11014.05956477. A single projection pass with cap 32 and a mass restart retained 32 triples with no change in initial charge. Both tied the record. These use different restarts and do not measure a relative speed advantage.

On the [historical five-offer completions](shift_points.md), four passes with cap 16 admitted 52 and 49 cuts respectively, recovering 11,007 for both choices 20 and 58. These runs start from a weaker record and demonstrate that separation works in the presence of a surviving integer assignment. They contribute no new global improvement.

## Reproduction

The trial script verifies work accounting, checks that the original bank and recipes are preserved, recomputes every appended modular image with Python integers and replays published proofs against the original observations in an isolated process. Remove `--check` and give a new output directory to produce another set of trials. The restart proposals and initial banks are frozen for these comparisons.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-reach.AOhb4FEy
L="$Q/restart/install/bin/larch3"
python -B tests/topology_certify/modular_cli.py "$L"
python -B docs/atg/reach_points.py "$Q" "$L" "$Q/points" --check
~~~

The [CLI regression](../../tests/topology_certify/modular_cli.py) includes a stale full point, single-cut and unrestricted batches, repeated refits, a stable checkpoint, independent reconstruction, malformed option limits, budget stops and receipt replay after removing discovery artifacts.

## Sensitivity to a complete simplex basis

A second build accepted the full saved HiGHS basis for the same 17,750-row checkpoint. It installs 1,177 rows, including 299 basic rows with zero mass. With two passes and cap 16 the 32 cuts contained 254 terms. The final charge was 11013.96636791 with 7,156,232,714 work. With cap 200 the 400 cuts contained 10,469 terms and reached 11014.00526703 with 10,548,363,261 work. All six numerical solves converged. The [complete basis](../../../ogi-phylo-results/atg-reach.AOhb4FEy/points/joint/highs.txt) changes which candidates appear even at the same initial objective. The narrower selection therefore has a measurable failure case. Both receipts replayed independently.

~~~sh
python -B docs/atg/reach_points.py "$Q" "$Q/basic/install/bin/larch3" "$Q/points" --check --full-basis
~~~

## All-terminal partitions as an additional d1 control

The [offline proposal engine](reach_points.cpp) extends the all-terminal method to the 245 terminals of d1 including the reference. Pricing a candidate visits only tips carrying nonmodal states. Each distinct nonmodal state within a current cell adds one subdivision. A cell containing no modal state loses its old representative. The [driver](reach_points_genotype.py) groups 3,292 informative sites into 2,777 patterns, chooses a cheapest copy of each and independently computes the exact number of distinct joint tuples before admitting any row. Its excess demand is the tuple count less one and less the sum of the individual site floors.

Starting from the 17,761-row checkpoint, six refits accepted 3,063 violated 32-site inequalities. A second search truncated the greedy prefixes to six sites, checked them again and accepted 2,182 inequalities in ten refits. All completed refits stayed within 0.00000001 of the original numerical LP charge 11014.05442539544. None assigned mass above 0.000000001 to a new row. The next refit in each search was unresolved under the 55-second solver budget. These exploratory pools do not change the checked lower bound. On this instance cutting individual fractional assignments repeatedly left alternative assignments with equal objective. A useful next test would retain several such assignments and rank by shared violation or add parity cuts on the newly tight rows.

~~~sh
P=../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/bank.txt
D=$(mktemp -d)
g++ -O3 -std=c++20 -shared -fPIC docs/atg/reach_points.cpp -o "$D/partition.so"
python -B docs/atg/reach_points_genotype.py "$P" "$D/grow" "$D/partition.so" --rounds 6
python -B docs/atg/reach_points_genotype.py "$P" "$D/grow6" "$D/partition.so" --rounds 10 --starts 224 --width 6
~~~
