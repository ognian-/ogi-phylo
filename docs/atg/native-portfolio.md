# Native donor retention and bounded clade exchange

The [native controller](../../src/larch3_plateau.cpp) can send several checked alternatives to [named-clade exchange](../../src/larch3_plateau_exchange.cpp). Each production contributes a whole partition of the same named clade. The exchange may combine partitions that were unavailable together in the physical Source. Its output still has to pass full-tree reassignment, reference, alias and observation checks. Only the resulting verified TREE enters the owner's usual offer, membership and chart-settlement process. The Source remains the scope of its exact chart.

## Controls

| Option to `larch3 optimize` | Behavior |
|---|---|
| `--clade-exchange` | Collect checked in-run alternatives. Try exchange after the ordinary jobs, or first when explicit donors are supplied. |
| `--donor PATH` | Supply a TREE or DAG, up to six paths. Snapshot the inputs for all later generations. Requires `--clade-exchange`. |
| `--exchange-source` | Include a fresh snapshot of the owner's retained DAG. Requires `--clade-exchange`. |
| `--plateau-spr-seconds 0` | Start at the exact singleton chart, run the enrichment menu and check its plateau. Requires `--clade-exchange`. An interrupted nonzero SPR phase cannot qualify this way. |
| `--path-releases` | Add a separate [indexed path](optimizer-host.md#indexing-paths-beyond-two-releases) pass with three through six releases, width at most 48 and debit at most 40. Requires `--repair`. |
| `--path-work N` | Budget the indexed pass, default 500,000,000 work including a four-fifths replacement sublimit. Capped passes remain open. |
| `--adaptive-chart` | Let the owner and regional charts independently select dense or sparse numerical profiles at preparation. Exclusive with forced `--sparse-chart`. |

The default invocation keeps its existing search order, founder check, admission limits and terminal publication reserve. The additional jobs each have a 205-second ceiling further shortened by the remaining search time and the measured admission and write reserve. Clade exchange uses the worker memory allowance and 60 billion work units including snapshot bytes. In the ledger, `offered_TOTAL` names a verified producer candidate. Screened ties may have `offers=0`. Use `enrichment-offer` records to check actual admission, chart settlement and the resulting score. A verified quote can survive as the best checked witness when settlement is incomplete.

## Which alternatives survive

* [SPR](../../src/larch3_plateau_spr.cpp) preserves up to four checked endpoints within four points of the exact owner. Lower TOTAL comes first. Among tied candidates choose the one farthest from its closest already selected partition profile, starting from the current handoff witness. A separate fingerprint includes zero-change resolutions for this selection. Fingerprint collisions can lose opportunities and have no authority over eligibility for ordinary admission or proof. The distance pass has a 40-million work limit and exported files have a combined 128 MiB limit.
* Regional search can submit up to four alternatives at or above the incumbent on its first pass at a given score. Four recent enrichment files survive for exchange, preferring lower totals. Repeated byte-identical files do not consume additional automatic slots. Existing strict, neutral and regret filters still govern owner admission.
* For **equal-score exchange results only**, screen a copy of the incumbent, admit at most one owner-changing tie per incumbent score and reserve chart capacity. If the owner has $E$ edges and $N$ nodes and the exchange chart reached width $w$, use $(E+1-N)w^2$ as a proxy for extra pairwise products. A tie consuming more than a quarter of the remaining chart combination allowance stays on disk. This is a conservative scheduling heuristic fitted after the pilot. It can miss productive ties. Strict improvements bypass this screen.
* A changed generation requires another round. When explicit donors ran first, changed automatic history also requires another exchange. An unadmitted better witness on an unchanged owner ends the run as unresolved. Checked exchange outputs are never fed back as fresh history entries.

## Follow-up runs

The [integrated results](NATIVE-AB.md) include a later 59,406 witness from two distinct 59,408 trees. With both `--paid-first` and `--path-releases` the indexed pass now precedes regional search. The earlier measurements below used the original ordering.

## Diagnostic runs

The initial binary in `../ogi-phylo-results/atg-ab.AcpRA1PF/bin/initial` predates the tie pressure guard and explicit path allowance. The following results motivate those changes.

| Run | Observation |
|---|---|
| `live/inrun-d2`, 1 CPU, 4 GiB, 24 s SPR, 80 s total | From 503, reached 493 / UA 0. Preserved one 493 SPR donor at partition distance 20 from the last wave anchor and regional alternatives at 493, 493, 493 and 494. Exchanging these five with the incumbent and live Source used 461 products, 555 rows and width 3. The 493 tie advanced generation 6 to 7. A repeated regional pass hit its reserve. The result was bounded with an exact terminal chart. |
| `live/d4` | A 14,242 founder reached 14,240 / UA 0, still above the historical 14,229. A flat path pass used all 400 million replacement units after 51,724 prices. Of 2,524 eligible paths, 755 remained open. |
| `live/s1` | The first strict exchange reached 59,412 / UA 1. Its different tied successor added 1,164 nodes and 7,314 edges. Settlement failed after 47.48 s and the terminal chart remained incomplete. The older ledger did not record the precise chart stop. The new proxy is 362,976 products, above one quarter of even the full one-million product allowance. |
| `live/s2` | From 59,412, strict exchange reached 59,409. An equal-score exchange added only two nodes and five edges, then a pure refinement reached 59,408 / UA 1. The proxy for this tie is 176 products. Publication was checked at the time limit. |

The repeat in `live/s2-guard` used `bin/guard`, one CPU and a 270-second allowance. The controller admitted the small 59,409 tie and reproduced the same 59,408 / UA 1 witness, SHA-256 `170bcd79dadfa5cdcc04587c57f1ebf55a09832ef9933404bd3162bc2e753846`. The run took 89.14 seconds. Its terminal chart was exact and the indexed path menu finished within 147,176,026 work units. Regional search stopped at `basis_unverified`, leaving the plateau unresolved. This replay tests the guard. Whether the intermediate tie helped the pure pass requires a separate control. Regional charts still used dense profiles in this build. The current controller propagates the profile policy to regional search and reports its effective mode, stop and work separately.

Reproduce the d2 configuration at repository root with a free CPU and a new output directory. Search trajectories under wall budgets can change with load.

```bash
results=../ogi-phylo-results
taskset -c 11 "$results/atg-ab.AcpRA1PF/bin/initial" optimize \
  --source "$results/universal-spr-grammar.Y6PJCZcr/runs/d2/initial-cold/witness.pb" \
  --out "$(mktemp -d)/d2" --threads 1 --memory-mib 4096 \
  --plateau-spr-seconds 24 --seconds 80 --clade-exchange --exchange-source \
  --adaptive-chart --repair --path-releases --repair-portfolio --repair-loss-rows 3
```
