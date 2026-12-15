# Spending saved proof work on a different partition

After a cheap witness update, can we improve the certified lower with the remaining budget? **The adaptive schedule narrowed five of nine comparable d-series gaps and tied the other four.** Repeating the ordinary proof at the same limits did not narrow any. The adaptive gains come from complete, independently verified lower receipts on one observation basis. The controller takes their maximum. Adding credits for overlapping site blocks across receipts would be invalid.

Across 192 runs on 48 slates, both releases replayed all 1,465 admitted proofs. The two discovery policies requested 184 additional attempts and 183 verified.

## Historical cold-tree founders

The first three policies all found the same L on these ten problems. The reported U is common to refresh, repeated discovery and adaptive discovery. The two work columns measure the extra post-search production and verification in millions of native units. The d8 dash records failure to obtain an initial bracket.

| Founder | Ordinary U | L before | L adaptive | U | Adaptive gap | Repeat work | Adaptive work |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 12,517 | 4,957 | 9,331 | 12,482 | 3,151 | 22.07 | 28.30 |
| d2 | 497 | 480 | 480 | 497 | 17 | 44.59 | 30.98 |
| d3 | 9,406 | 4,002 | 5,499 | 9,387 | 3,888 | 43.65 | 30.52 |
| d4 | 14,498 | 3,449 | 7,174 | 14,475 | 7,301 | 23.54 | 29.66 |
| d5 | 393 | 392 | 392 | 393 | 1 | 74.44 | 47.68 |
| d6 | 863 | 825 | 825 | 854 | 29 | 51.30 | 43.02 |
| d7 | 4,279 | 3,189 | 4,107 | 4,269 | 162 | 92.86 | 41.51 |
| d8 | — | — | — | — | — | 0 | 0 |
| d9 | 1,799 | 1,756 | 1,764 | 1,799 | 35 | 63.48 | 47.59 |
| d10 | 634 | 583 | 583 | 632 | 49 | 46.14 | 35.78 |

The large gains came from a recognizable failure of the first proof. It had sealed no multiblock partition on d1, d3, d4 or d7. Selecting columns with excess cost in the best checked witness and repricing a joint partition raised L by 4,374, 1,497, 3,725 and 815 respectively. D7's next partition based on site supports added another 103. D9 gained 8 from the support schedule after an ordinary attempt. D3 illustrates why the controller retains earlier proofs. The second schedule proved only 3,995 after the first had proved 5,499.

Across the nine comparable founders the ordinary, refresh, repeat and adaptive policies spent 927.70M, 434.05M, 896.14M and 769.08M total proof and verification units. The two discovery policies spent 462.09M and 335.03M above their pre-discovery passes. Method and candidate selection accounted for 343,453 and 16 of those units respectively. The ordinary repeat can reselect a distant profile, while adaptive decisions here used already measured feedback. Actual partition construction is charged in the producer. All 16 adaptive discovery receipts verified. The second repeat on d7 stopped during verification, leaving 15 of 16 verified.

We also compared the completed receipts at the same additional work thresholds. Counting only completions within 15M extra combined units per founder, adaptive discovery raised two lower endpoints by 2,312 in total. At 30M four improved by 10,411. At 50M all 16 attempts fit and the total gain reached 10,522. Repeat produced zero gain at every threshold. These are retrospective prefixes of the recorded work, so a producer run afresh with a smaller allowance could choose a different proof.

These are results from limited cold starts. The [historical bound table](bound-history.md) contains stronger certificates on these problems. On d10 the ordinary arm checked 631 but certified only 634. The three refresh-based arms checked and certified 632. Post-search discovery cannot undo a loss in earlier search guidance.

## D8 needs a first certificate

At 120M verification units the ordinary first receipt exhausted the pool and all four arms checked 2,241 without establishing a bracket. Enabling compact cover transmission in all arms made the first lower 2,115 affordable. Refresh certified 2,227. Adaptive discovery raised L to 2,127 with witness blocks and then to 2,192 with support blocks, reducing the gap from 112 to 35. Total production plus verification came to 56.54M units. With the original transmission and a larger 1B verification pool, adaptive discovery reached the same interval for 227.02M units. These are sensitivity tests on the same founder.

## What the generated cases isolate

The historical cohort supplies two interventions on each of 18 founders. All 36 first retries were ordinary and matched between repeat and adaptive on source, submitted literal and prior bracket. They raised the summed lower by 16 in each arm. The second retry supplied the separation.

| Second attempt | Stronger lower | Extra lower units | Total work for both attempts across 36 slates |
|---|---:|---:|---:|
| Ordinary, distant submitted literal | 0 / 36 | 0 | 359,061,114 |
| Support blocks, best submitted literal | 30 / 36 | 169 | 359,783,420 |

On every adaptive trajectory, the support attempt used the same grammar, literal and net producer allowance as its first ordinary retry. In the repeated-ordinary control all 36 distant submissions changed the literal, but the grammar's own score prevailed for the upper each time. That arm also paid for the distance scan. Across both attempts, selection cost 62,519 units for repeat and 72 for adaptive, already included in the table. At a 10M additional-work threshold per slate, the observed prefixes yielded 16 and 121 lower units respectively.

After summing both interventions within each founder, adaptive discovery narrowed 15 gaps versus repeat, tied three and lost none. Compared with ordinary it narrowed 16, tied one and lost one. Checked trees matched across all generated arms. On test-049 graft, the four intervals in ordinary, refresh, repeat and adaptive order were 220–317, 218–317, 220–317 and 222–317. Test-003 hold went the other way. Ordinary had proved 285 earlier and the later adaptive passes only reached 284, with the same certified 409 upper.

This suggests a focused rule to test prospectively. When the initial proof failed to seal a partition, try witness excess first. When a partition exists, compare a new support partition with the best earlier partition on the same witness before looking for a distant witness. Retain the strongest prior lower through this process. The generated slates were deliberately chosen after earlier evidence of variation, and the two policies change both the second method and the submitted witness. A crossed comparison of method and witness on fresh founders would separate those effects.

## Design and accounting

The comparison fixes the search seed, source, ordered donors, search slices and both proof pools within each four-arm slate. The ordinary arm retains full proofs on improvements. Refresh holds a final reserve and sends witness-only receipts when a verified lower is available and the checked score improves the proven upper. Repeat adds discovery passes using the ordinary proof producer. Discover uses the same scheduling mechanism to choose an alternative method. The first ordinary retry uses the current best tree. The second can search the retained pool for a distant score profile. The adaptive schedule can instead try a partition on the sites where the best tree exceeds their intrinsic floor or a partition based on site supports. Unselected sites still receive their singleton credit. No arm enables guide reuse on refresh. Comparing discover against repeat measures the effect of replacing the producer within this policy. Comparing either one against refresh measures the value and cost of spending the saved budget.

* The ten natural founders use the historical initial-cold literal trees, 16 shared rounds, one job per slice and seed 799403361. Production allows 20M per proof and 65M across the run including guidance and method selection. Verification allows 120M across the run. Two d8 sensitivity slates separately enable compact transmission or raise the verification pool to 1B.
* The generated cohort uses the 18 founders where the preceding [integrated study](../../../ogi-phylo-results/atg-realize.tKbsBRi2/integrated/portfolio.tsv) recorded different lower endpoints across interventions. Each founder contributes two slates. Hold uses five input trees. Graft adds the archived 0-graft donor. The protocol keeps the original routing, four shared rounds, compact proof emission with preserved advisory weights, 5M production per proof, 30M production overall, 120M verification and seed 788039. These retrospective choices enrich the sample for possible lower movement. They cannot estimate how frequently the method helps on new founders.
* Work here includes charged production, guide construction and native verification, including failed attempts. Separate columns give selection work already included in production, other operations and process times. Fresh external replays check each finished trajectory with the producing release and an earlier release. Those replay processes are external validation and their CPU times are separate. A shared implementation across releases means this is also a compatibility check.
* A positive improvement in the aggregate contrasts means a larger certified lower or smaller upper, gap or checked cost. For generated cases we sum the two arm differences within each founder before classifying a win or loss. The matched discovery subset requires the same source hash, literal pin and pre-attempt endpoints. It excludes unmatched subsequent attempts. The full-slate comparison retains those attempts.

## Evidence and reproduction

The archived [manifest](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/natural/PLAN.json) pins inputs, tools, CPU assignments and native commands. The preliminary two-round d1 and d3 feasibility checks and four generated pilot solves in `pilot/` are separate. Run from the checkout with Python 3.11 or newer. The archive uses executable `71066ea5…` and CPUs 0 through 3, 11 and 12. Concurrent workloads varied, so wall time is descriptive. Specify a different list of CPU IDs with `--cpus` if needed.

```sh
archive=../ogi-phylo-results/atg-survive.CYM2Q0qV
legacy=../ogi-phylo-results/atg-realize.tKbsBRi2/final/install
dest=$(mktemp -d)
python3 -B docs/atg/survive_natural.py run "$dest" --install "$archive/first/install" --legacy "$legacy" --cpus 0,1,2,3,11,12
python3 -B docs/atg/survive_natural_grade.py "$dest"
```

The capture driver starts both replays. The grader checks those saved results, reconstructs the admitted bracket from verified proof events and reconciles work debits. On the original host the grader can compare existing tables in `$archive/natural`. See `summary.tsv` and `paired.tsv` for trajectory endpoints, costs and differences, `attempts.tsv` for proof-level attribution, and `matched.tsv` for discovery inputs. `switches.tsv` compares successive attempts inside an arm and `prefix.tsv` gives the work thresholds. Paired differences are after minus before. The manifest contains absolute paths.
