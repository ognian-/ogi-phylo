# B19.2 · Growing the d10 named family through separated edits

**The third grammar contains $5.115343870430189\times10^{123}$ distinct named trees at 629, 15.26 times the A18 M family.** All three growth stages preserve every previous winner. The search found no 628 tree. This is a construction result within the tested menus. Global optimality and completeness across unrestricted topologies remain open.

[Exact integers and meters](A19-B19/d10-enrich.tsv) · [contacts](A19-B19/d10-enrich-contacts.tsv) · [restrictions](A19-B19/d10-enrich-orders.tsv) · [capped proposals](A19-B19/d10-enrich-lift.tsv) · [necessary condition](A19-B19/d10-enrich-distance.tsv) · [replay pins](A19-B19/d10-enrich.sha256)

## Menu progression

We retained the A18 reference, 297 named tips, 312 active positions and binary rooted objective. Each batch starts from all live named splits of its predecessor. The native chart recomputes the cheapest score over that split menu, counts unordered rooted named trees exactly, emits a grammar of all winners and materializes one tree. Each production run passed `verify-symbolic` and an independent physical witness rescore. The separate context study rebuilt the raw accepting quotients and checked all three successive language differences with zero losses. Its third quotient has 312,269 classes and 4,334,512 arcs.

| Menu | Named splits priced | Child products priced | Accepting states | Accepting products | 629 trees |
|---|---:|---:|---:|---:|---:|
| M, A18 starting family | 3,907,903 live | — | 615,561 | 46,005,507 | 3.353064e122 |
| First, separated rotations | 3,946,019 | 276,496,525 | 634,632 | 48,657,855 | 6.206077e122 |
| Compact, identical first menu | 3,946,019 | 4,111,701 | 299,574 | 3,972,050 | 6.206077e122 |
| Wave, reprice and 262,144 orientation draws | 4,056,288 | 132,279,522 | 715,224 | 53,317,305 | 1.073117e123 |
| Third, reprice and 1,048,576 orientation draws | 4,436,068 | 347,606,252 | 978,335 | 68,190,568 | 5.115344e123 |

Table counts for wave and third describe their final charts. The linked meters include the initial reprice. The A17 adaptive single-NNI procedure tested 120,378 and 474,522 candidates, admitted 114,672 and 448,190, and added 117,739 and 409,153 distinct splits respectively. Chart recombination can use newly available productions in many other contexts. Only the first increase, 85.09%, measures addition of the separated packages alone. Different budgets and evolving inputs preclude a head-to-head comparison of acquisition policies here.

## Two ends of a physical path

The [generator](../tests/topology_family/a19_enrich.cpp) draws an eligible raw M state with at least five tips, uses one accepting exterior per state and samples two disjoint rotations $((x,y),z)\to((x,z),y)$. One rotation may lie within any of the three untouched subtrees of the other. The fork variant puts the rotations on opposite branches. The inner rotation descends past zero to six unchanged siblings. Rejoining those exact siblings and the accepting exterior gives the two single prices and simultaneous price on a shared physical tree. These draws weight states and productions and can repeat a path.

Of six million probes, 5,983,682 were legal. Of those, 2,391,618 ended at 629 and 1,743,032 at 630. **665** ended at 629 despite one 630 half. In 4,443 cases the joint score beat the additive prediction from the two individual changes. A pilot requiring a missing split at each end found no admissible recovered packages. We relaxed that requirement for recoveries only and reused the pilot's random prefix. The selection and ranking results here are exploratory.

The first purchase takes up to 8,192 packages per category, requiring both single scores and the joint score to be at most 630 and at least one fresh split within the category. The [path checker](../tests/topology_family/a19_enrich_audit.cpp) reconstructs all 17,714 original paths, changed scores, atom weights and exact split purchases. Their union has 38,116 new splits. Every reported tree comes from a legal production and physical subtree choices.

| Restriction bit | Singles | Joint | Offers | Distinct new splits | Share of first gain if purchased alone |
|---|---|---|---:|---:|---:|
| 1 flat | 629 and 629 | 629 | 8,192 | 18,973 | 79.61% |
| 2 recovered | 629 and 630 | 629 | 378 | 623 | 0.65% |
| 4 dormant | at least one 629 | 630 | 8,192 | 16,931 | 19.84% |
| 8 uphill | 630 and 630 | 630 | 952 | 2,068 | 1.49% |

The two categories ending at **630** together recover **21.55%** of the first gain. These scores apply to the sampled path. Another context or combination of the same rights can pay 629. Category gains overlap. To grade any subset we restrict the final compact grammar by Boolean tests on its named splits and recompute its count. Every subset considered lies between M and the full first menu, both of minimum 629. Its winners therefore coincide exactly with the full winners surviving the restriction. This shortcut would need a new proof on a score change.

### Which package first?

For the unchanged atoms, including siblings, let $W$ be the product of their raw inside counts and $L$ the product of inside counts summed over states per named span. At the edited parent let $E$ count accepting raw exteriors, $I$ all interiors on its span and $H$ its aggregate support. The direct predictor uses $WE$, inside uses $L$ and the A18 joint predictor uses $LH/I$. A constructive count credits $WE$ when the response including price survives, $W$ when the chosen exterior suffices at 629 and zero otherwise. Each is a per-offer feature. Summing such credits can double-count trees.

| Ordering by M features | Gain recovered at 16 | At 256 | At 4,096 |
|---|---:|---:|---:|
| First occurrence | 0.04% | 0.95% | 19.76% |
| Fixed shuffle | 0.35% | 3.84% | 35.25% |
| Inside | 0.20% | 1.57% | 30.83% |
| Direct | 1.13% | 2.48% | 19.22% |
| Joint | 1.08% | 3.14% | 21.37% |
| Constructive | 0.15% | 3.01% | 49.97% |

All six orders use the same proposals and old-chart information. Budgets match offers. Split counts and costs differ. The strong A18 single-rotation joint signal weakens here. A follow-up should track conditional activation at each end of the path after the other end is available and repeat on unseen menus with matched split and work budgets.

## Native restricted exterior quotient

Use `symbolic-topologies --source TREE.pb --menus LIST --compact --out DIR` and `verify-symbolic --source TREE.pb --menus LIST --compact --result DIR`. LIST contains one path per line to an A17 grammar or a three-column named split supplement. This fixed-menu mode emits `restricted.tsv`, `restricted.pb`, the menu and batch receipts, and a distinct result schema. Raw profile queries and adaptive rounds still use the ordinary mode.

The [native implementation](../src/topology_family_restricted_menu.inc) first propagates possible Fitch masks at each site bottom-up over **all** named splits, then possible exterior masks $Q_k$ top-down, starting with the reference and joining with all sibling options. For response $a$ and internal score $c$, define
$$
d_k(q)=[a_k\cap q=\varnothing],\qquad b_k=\min_{q\in Q_k}d_k(q).
$$
Group by all $d_k(q)-b_k$ and retain the least adjusted price $c+\sum_k b_k$ with every tied product. Equality of residuals means a constant price difference in every legal exterior. Substituting a tied representative under a sibling preserves each parent's price function because every such sibling and parent exterior induces one of the child's tested exterior masks at that site. This gives a congruence by induction. A strictly more expensive equivalent response cannot occur in a winner. Each named tree has a unique split and recursively unique retained child classes, so tied products count disjoint trees. Cross-site independence is unnecessary. The same physical split and child pair is used across sites.

Recompute domains on every menu change. Restrictions of an already verified winning family are safe under the equal-score argument above. Arbitrary extensions can distinguish previously merged classes. On first, compact repricing preserves the exact integer, reduces product probes **67.25-fold**, peak width 188 to 6 and producer memory from 2.94 to 0.85 GB. Building the domains costs work. Total metered work falls from 26.95 to 12.18 billion. First and wave used the pre-change binary, compact and third the new one. Host load varied. Treat elapsed times as descriptive. [Native controls](../tests/topology_family/a19_enrich.cmake) include constant characters, exhaustive four-tip enumeration with three incompatible cherries, malformed combinations, resource exhaustion and changed artifacts.

## A18 capped standalones

The [independent lift](../tests/topology_family/a19_enrich_lift.cpp) reads the old grammar, observations and offer boundaries only. Combine live interiors of the three named components and ask how many old paths can complete the new response. On a raw match, take the old exterior count. Otherwise normalize over the projected exterior masks induced by old named parent splits with live sibling states. A match in price and residual against an old state permits its accepting contexts. A strict excess at equal residual has no winning old completion. In the remaining cases, lift one ancestor at a time with a live sibling and multiply by that sibling's interior count.

Distinct choices along this path correspond to different named decompositions. Matching normalized signatures on this domain lets one reuse witnessed counts since each credited exterior pays identically. Cache fully traversed queries by span, adjusted price, depth and residual. Retain the constructive subtotal at a limit. The calculation can miss deeper replies and newly active components. It yields a lower bound before independent grading.

* The old capped subtotals matched 756 of 967 independent standalone counts. Depth zero matches 965. At depth two **all 967** match, spanning J and N1–N4. Together with A18's 40,131 uncapped matches this accounts for all 41,098 recorded offers. This empirical equality concerns the single-offer gains.
* Per depth there are 86,582 local triples. Depth two uses only 32 ancestor joins and gets 71,612 memo hits among 86,614 calls. Building the projected domains visits 5,662,228 combinations over the five panels. The two depth probes share the domain preparation and include depth in cache keys. None hits the per-offer limits of 65,536 triples or 2,000,000 extension joins. Memo storage stops accepting keys at 500,000.

## A necessary screen at arbitrary separation

The [distance screen](../tests/topology_family/a19_enrich_distance.cpp) leaves **605,787 of 17,559,334,520** raw oriented rotations on M as possible receivers of a strict two-edit improvement. This is a necessary condition on one end of a pair. It does not enumerate improving pairs.

For two separated edges, put the inner rotation second when the cuts nest. For incomparable cuts either order works. The first rotation changes only the receiver's exterior. A18 ruled out a strict single move on M. The second rotation must therefore save at least one unit. At each site the internal tripod price is invariant under rotation, checked on all $15^3$ triples of DNA masks. For old and new tripod stem masks $u_k,v_k$, and a superset $D_k$ of exterior masks reachable by one edit, a necessary inequality is
$$
\sum_k \min_{q\in D_k}\big([q\cap v_k=\varnothing]-[q\cap u_k=\varnothing]\big)<0.
$$

To construct $D$, propagate possible masks for zero and one edit in both directions. At a join of two messages, a single rotation either lies below one input or changes that join. Include the branch changes with their unchanged sibling. For a change at the join of masks $a,b$, enumerate all $m,n$ with Fitch join $F(m,n)=a$ and include $F(F(m,b),n)$, then swap sides. Forgetting actual decompositions enlarges the set, as does allowing different sites to choose different changed exteriors. Singleton agreement is stable and permits sparse propagation.

The first pass indexes whether any site can save one unit, with 1,442,794,554 single-site scans after reuse. Among 1,760,290 orientations reaching the full sum, 1,139,084 have lower bound zero. The remaining negatives ignore the first edit's cost and shared path. Joining the residual candidates with coherent reverse paths, preserving the price paid on that path, is the next strict search. We have no exclusion beyond this screen and the sampled contacts. The earlier SPR shells were not rerun here.

## Reproduction

Run the [campaign driver](../tests/topology_family/a19_enrich.sh) with a native binary, a new output directory named `enrichment`, and the sibling results root containing the pinned archives. Allow 8 GiB for the native charts and several GiB for receipts. C++20 with GMP and Python are needed only by the external experiments. The native producer and verifier keep the existing libogi and ckit dependencies.

```bash
repo=$PWD
tests/topology_family/a19_enrich.sh /path/to/larch3 /scratch/new-run/enrichment ../ogi-phylo-results
(cd /scratch/new-run && sha256sum --check "$repo/publication/A19-B19/d10-enrich.sha256")
```

The work and time table covers native production and verification. The external experiments report probes and counts of joins or scans. A single end-to-end wall time or memory peak for the whole campaign is unavailable.

The measured run used staged commands under `larch3-A19-B19.eMcgLgLA/enrichment`. The driver collects those stages in order. All 48 deterministic pins were checked on the staged run. Timings and binaries stay outside the deterministic manifest. The compact controls passed independently. The six-million-draw replay includes the pilot prefix and omits the superseded selection policy.
