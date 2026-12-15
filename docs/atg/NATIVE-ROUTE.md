# Choosing which grammar changes to price

[Public commands](../../README.public.md#choose-producers-under-a-shared-work-allowance) · [Matched schedules](route_results.md) · [Exhaustive enumeration](route_oracle.md) · [Historical inputs](route_frozen.md) · [Common partners](route_close.md) · [Temporal experiments](route_temporal.md)

The [joint controller](../../src/larch3_joint.cpp) has three new opt-in decisions. How much work should it spend on a producer before the next search? Which contacts that lose in isolation should it try together? When can the history of the same production change a tied choice?

All three decisions are advisory. A price refers to one derivation of the current grammar, with all columns and the fixed reference edge evaluated together. Structural traceback, literal reassignment, checking and the shared writer still govern admission. Independently verified proofs on the original named observations govern the global interval. A lower price inside one grammar can improve an upper bound through a checked tree. A failure to find that tree excludes no outside topology.

## One allowance for producers

For `joint --shared-grammar`, specify both `--route` and `--route-work`. At each eligible search slice the controller reads the last exact commit. The input pool includes the current checked owner, the committed grammar and available distinct donors. Deadlines, pending writer updates, exhausted resources or a closed interval can preempt a call.

| Schedule | Action before ordinary named requests |
|---|---|
| `base` | Root-conditioned repair |
| `expand` | Repair and an incremental chart with up to three extra neighbors |
| `wide` | Same chart with up to 65,536 extra neighbors, still subject to the chart caps |
| `retain` | Spend up to one configured batch of tied donor attempts, then try repair |
| `uphill` | Try a jointly profitable bundle including an individually costly contact. Try base repair on failure if affordable |
| `exchange` | Optimize the unrestricted union grammar under the ordinary resource limits and screen the checked literal for strict improvement |

The same owner and grammar generation suppress a second strict call of the **same method**. A different method can still run. The ledger records a `route_skip` for repeated attempts. Retention has its own slot count. A successful offer may change the grammar before the next producer in the same slice.

The lifetime allowance includes decisions, successful and unsuccessful producer work, fallback calls, named requests and their conditional prices. Request and condition each receive the smaller of the remaining allowance and their normal per-call cap. Reconciliation uses

~~~
route_work = decision_work + root_work + retention_work + uphill_work
           + exchange_work + request_work + conditional_work
route_remaining = settings.route_work - route_work
~~~

An absent counter contributes zero. The allowance can run out before the search rounds do. A decision reserves 132 units for bookkeeping and six linear scores, then charges four units per donor and original column compared. A decision that cannot pay its next increment forfeits the unusable remainder. A wall deadline charges the decision work actually metered. Profile intake, writer commits, proof work, recovery and subsequent search slices keep their existing budgets. Wall seconds and peak memory should be reported separately. Work units express bounded native operations and can have different runtimes.

### Online and fitted policies

Without a model, `auto` estimates the first charge as 256 times one plus the numbers of nodes, edges and columns. Later it uses the previous slice's producer charge. Opposing signed site demands make a fork contested. The controller tries expansion on an affordable contested fork, prefers retention when at least two donors each win and lose on different columns and the estimate fits one quarter of the remainder, and tries uphill after a stall. Base repair is the fallback. The full panel remains optional.

A [fitted model](route_grade.py) selects **one schedule at the initial fork**. Its labels come from complete trajectories of the six fixed schedules. Later decisions continue the schedule without applying an initial-fork model to a changed population. Retention reverts to base when unavailable. The same lifetime limit applies throughout.

The [native model reader](../../src/larch3_joint_route.cpp) accepts `--route-model p1,...` with `--route auto`. After the version come six blocks, in the order of the table. Each contains estimated remaining work, a signed intercept and 12 signed slopes. Costs are nonnegative integers below UINT64_MAX. Signed magnitudes are bounded by one billion. Use one scale for all utilities. The 12 nonnegative features are clipped at ten million.

| Zero-based positions | Quantity available before choosing a producer |
|---|---|
| 0–2 | Committed nodes, edges and original column count |
| 3–5 | Owner TOTAL, actual reference cost, TOTAL less the verified floor (zero floor if unavailable) |
| 6 | Distinct other donor trees compared |
| 7–8 | Sums of positive and negative magnitudes of owner minus donor cost over donor and column pairs |
| 9–10 | Counts of strictly positive and strictly negative differences |
| 11 | Number of donors exhibiting both signs |

The highest affordable signed score wins. Ties follow table order. Retention and uphill also require opposing demand, and retention requires a remaining slot and a committed score equal to the checked owner. Without an affordable choice the controller attempts base repair within the remaining budget. A model can predict either downstream witness savings or reductions of the independently replayed proof gap.

## Looking through an initial loss

Use the [exact-use chart](NATIVE-RETENTION.md#1-an-exact-use-chart). Write E(S) for the cheapest derivation using exactly the marked contacts S and C(U) for the cheapest one using any subset of U. The unmarked baseline is B = E(∅). An eligible anchor a satisfies

~~~
1 ≤ E({a}) − B ≤ K
~~~

A more expensive singleton never enters the shared grammar on credit. The [pilot](../../src/larch3_root_seed.cpp) uses an ordinary degree-two chart on the full catalog only if the catalog exceeds the requested panel and support sampling is enabled. It favors globally strict pairs with a flat optional endpoint, then competing root-specific improvements. It tries to keep whole supports and diversify parent slots before filling by seeded identity. All pilot work is charged. The second chart reprices the chosen marks with exact support identity through degree three.

The [ranking matrix](../../src/larch3_root_uphill.cpp) has one row per anchor. A column U is a single partner or an unordered pair. Store the positive gain C(U) − C(U ∪ {a}) only if no proper subset of U yields positive gain from a. A nonzero entry requires a single derivation using all its contacts. The solver retains its exact root reply and rechecks the directed saving and marks before traceback. Filtering to minimal contexts can hide improvements from combining already profitable pairs.

* `sum` orders by total gain. `dedup` keeps a representative of each identical sparse response row.
* `greedy` prioritizes the number of previously uncovered partner sets. `shuffle` independently permutes partner labels within each row and partner-set size for ranking. Real cells still decide price and construction.
* `residual` chooses the row with the largest squared norm after projection away from previously selected rows. It evaluates sparse Gram inner products against at most eight pivots and uses fraction-free elimination. Checked arithmetic failure falls back to greedy coverage. This is a diversity heuristic. It has no guarantee of finding the largest individual entry.
* `best` scans all qualifying minimal entries for the cheapest complete tree. Once all prices have been paid this is a strong direct control.

The shared index matters twice. Within a matrix entry every observation uses one tree. Across entries even an identical partner label need not imply compatible anchor choices. A joint chart can test that second condition.

### Common-partner closure

`--uphill-close` adds at most one optional chart. Select the singleton partner h helped by the largest number of shortlisted anchors, breaking ties by summed savings then local ID. Require at least two votes. Take up to three of those anchors in shortlist order. A [restricted expansion](../../src/larch3_root_close.cpp) enables just those marks and h. It reuses unmarked replies outside affected partitions. The [winner](../../src/larch3_root_frontier.cpp) must actually use h and at least two chosen anchors, beat the minimal winner and pass strict incumbent checks. The solver can omit an incompatible third anchor. A dominated reply may have been discarded. An empty frontier provides no forced-use infeasibility proof.

The optional pass reserves work for publication and uses at most half the remaining time before the solver deadline. A local cap releases the temporary chart and preserves the earlier layout. The outer deadline, cancellation, memory or publication limits can still prevent a checked result. An allowance equal to a successful run's recorded work can be too small to pass the advance reserve. The nested `uphill` object records the ranking order, eligible anchors and minimal winner. The surrounding generic panel fields refer to the retention chart. Inspect `uphill.closure` separately from the original pair or triple. The top-level verified price is authoritative.

`--uphill-order conditional` chooses h by the same vote rule over **all eligible anchors** before shortlisting. For a profitable voter i, define g(i) = C(h) − C(hi). For two distinct voters the already priced triples give the redundancy

~~~
R(i,j) = C(hij) − C(hi) − C(hj) + C(h).
~~~

At each step choose the largest positive g(i) − Σ R(i,j) over previously chosen j. A repeated way to save the same point cancels its own proposed gain. A negative redundancy rewards complementarity. Restrict the shortlist to at most three voters, use the same h for closure, and fall back to direct minimal selection without a common hub. The second increment is exact at h. The third ignores a possible higher-order interaction. The prediction never authorizes a tree. The [historical residual census](route_frozen.md) exhibits both signs of error.

## Intervene only when history distinguishes a current tie

With `--retain-order predictive`, supply a history model, a current-only `--retain-base` and `--retain-focus`. Both models use the [retention feature contract](NATIVE-RETENTION.md#retention-model-contract). The base must have zero slopes on the last 16 inputs. The [gate](../../src/larch3_root_alias.cpp) finds the base leader among neutral contacts, then restricts history to its exact 12-feature equivalence class. A tied scalar prediction is insufficient. The group must differ in at least one history feature. The base still decides abstention. An explicit intervention plan can force a rank.

* `ties` permits reordering within that group, including differences due only to exposure.
* `motion` also requires a rise or fall in a mixed response on an actually shared partner.
* `flip` requires a strict positive-to-negative or negative-to-positive transition. Passing through zero is insufficient.

The [temporal sheaf](../../src/larch3_root_sheaf.cpp) compares matched identities on successive completed panels. Missing partners contribute exposure changes. Drift in the two directional gains alone does not count as a mixed-response change. At a neutral endpoint the present mixed effect is nonnegative. A strict flip requires a negative earlier effect, so repeatedly observing only neutral endpoints cannot expose it. [Interleaved training and held trajectories](route_temporal.md) separate this coverage question from the usefulness of the predictive operator.
