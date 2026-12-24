# B27 — Updating minimal blockers as donors arrive

A donor can change the best price without changing the alternatives that
remain optional. On d10, a proxy built from historical A18 moves recovered
the **entire named blocker family on 68 of 79 receivers one donor ahead**,
including 52 of 63 receivers in groups where the proxy and the physical
donor supplied disjoint new rights to the selected grammar. The forecast
weakened to 46 of 79 two donors ahead and zero at the stop.

All statements here concern conditional responses in finite menus. The
scores and counts carry no claim of global optimality.

## The exact update

A blocker is an inclusion-minimal set of **optional named splits** hitting
every current optimum. A split is the literal unordered pair of child
clades. A mandatory split would trivially block every winner by itself and
is excluded. We extend the [B26 factorization and price rules](B26-blockers.md).

1. Recompute viability after a monotone grant, including any previously
   dormant rules it activates. Rebuild dirty inside profiles bottom up.
   A changed row propagates to its parents. The row contains all ties as
   references to child profiles. Even if a child's named trees change with
   the same price and mass, ancestors still refer to the current child
   language. Memoize Fitch joins across grants.
2. Recover Cartesian cuts using just the winning arcs, as described below.
   A cut separates a freely combinable inside and outside among winners.
   Between successive cuts, pin one allowed profile at each child outlet.
   The projected local winner languages form a product. A minimal blocker
   lives in one factor because survivors in every factor could be combined.
3. Reuse a factor if its root, typed winning arcs, outlet pins and local
   mass match. If these signatures change, project the factor again.
   An identical set of local named winners still permits reuse.
4. For a strict enlargement, refine the old incidence classes by the
   inserted rows. Distinct old columns cannot merge. Expand each old
   minimal cover over the refined classes. Include singleton covers for
   formerly mandatory labels that became optional. For each inserted
   winner, retain covers that hit it and extend every miss by one of its
   labels. Remove supersets. Inductively every new minimal cover contains
   some old minimal cover, so this retains all possibilities. Removal or
   replacement of winners triggers a full local rebuild.
5. Reprice the named bans and their subsets on the complete grammar.
   Previously losing profiles matter here. A reusable winning family by
   itself gives no reusable counterfactual price.

### Exterior classes without a reverse Fitch chart

For a fixed clade, classify each distinct winning exterior by the **set
of inside profile IDs** it accepts at minimum cost. The root has a single
exterior accepting all optimal root profiles. Suppose an exterior class
at parent $m$ has multiplicity $k$ and accepts $C$. For every fixed
split $m=a\sqcup b$ and sibling profile $y$ at $b$, form

$$
 C_a=\{x : (a,x,b,y)\text{ is a winning arc into some }z\in C\}.
$$

If nonempty, add $k\,n_b(y)$ to the multiplicity at $a$ of class $C_a$,
where $n_b(y)$ counts best named interiors for that profile. Repeat in
the other direction. Each child exterior has a unique parent, split and
sibling tree. Grouping by the accepted set avoids counting that exterior
once per allowed child profile. All inside trees with the same profile
and price are interchangeable.

At clade $m$, the sum over classes of $k\sum_{z\in C}n_m(z)$ counts
global winners visiting $m$. A Cartesian cut requires this sum to equal
the global count **and** exactly one distinct nonempty accepted set.
The first test enforces mandatory presence. The second says every exterior
accepts every live interior. There is no single-profile assumption.

The [updater](../tests/topology_family/b27_block_delta.py) recomputes
these exterior sets each step. Their worst-case number is exponential
in profile diversity. The observed maximum was two. An independent
full inside and reverse chart checked every price, count, winning arc,
fixed profile and cut mass. Rebuilding every local projection checked
incidence classes, transversals and all named labels. The
[native B26 checker](../tests/topology_family/b26_block.cpp) separately
recovered the named blockers on full columns, checked sparse repairs
against direct reevaluation and verified four charge schedules.

## Measured work and price sensitivity

The [work ledger](A27-B27/b27-block-work.tsv) covers 79 initial menus and
411 updates. The 10 selected paths include all 204 donor transitions.
The 69 alternates include the first two transitions and a single cumulative
update from there to the selected path's stop.

| Work on updates only | Rebuild | Incremental |
|---|---:|---:|
| Inside profile products | 253,731 | 38,424 |
| Fitch joins including exterior processing | 1,116,193 | 9,550 |
| Projected local winner rows | 12,498 | 453 |
| Named blockers generated | 86,436 | 6,402 |
| Profile transitions for hard bans | 123,885,384 | 13,899,122 |

The exterior pass also made 147,719 winning-arc visits. Of 5,994
nontrivial factors, 5,803 reused their signatures and 81 matched after
projection. Thirty-five grew by 49 inserted rows in total, 75 were new
and 448 retired. Over 80,000 named blockers were reused. Counting joins
omits viability scans, hashing, sorting, exterior-set operations, output
and native setup. These are operation counts, with both methods executed
as cross-checks. The research updater is Python. The native checker builds
a fresh chart per menu and repairs deletion or charge queries within it.

Across the 490 menus there were 107,785 current blocker occurrences.
Of these 86,315 were pairs, 20,390 triples and 1,080 wider. All 1,640
finite replacements belonged to pairs. For each current blocker $B$ we
checked the number of private winners using only one member of $B$.
Charging every member its finite gap adds the cheapest avoiders to all
private winners at the new minimum. Infeasible avoidance uses a test
charge of one and contributes no avoiders.

The [change ledger](A27-B27/b27-block-changes.tsv) distinguishes a lost
minimal blocker from a zero gap. For instance, 267 selected opening
blockers lost minimal status after one donor, yet just 122 allowed a
winner avoiding the whole ban. On the selected paths, 16 consecutive
comparisons changed the gap despite identical normalized joint usage
of all member splits. In those 16 the tie count under a fixed unit
charge changed even after normalization by winning mass. On alternates
at +1, 167 boundary counts changed with unchanged normalized usage, but
only 13 remained different after normalizing the boundary count by the
current winning mass. Independent factors can rescale raw counts.

## What could be forecast from wave one?

The [locked protocol](../tests/topology_family/b27_block_protocol.txt)
uses seeds 49101–49140 in ten d10 groups. For each opening we kept the
selected four-right packet and the first seven alternatives available
in order. Group 8 supplied six alternatives. Each receiver had the same
opening background with just its packet. Later each received all literal
splits of the donors generated on the selected path. Alternate outcomes
are conditional on that shared stream. The effective replication unit is
the group, and many labels arise together in a single factor.

Before the next donor, [six forecasts](../tests/topology_family/b27_block_freeze.py)
priced the complete predicted family, every opening ban and its avoiding
multiplicity. They used persistence, the known selected winner's splits
as a free source, the next one or two other packets, the source plus
packets adding rights, the source plus nonworsening new NNI neighbors,
or the source plus successive best strict A18 moves from the first 24
legal historical addresses per step. These are synthetic grants, with
no seat-budget or equal-work claim. The wave-two forecast is reused
unchanged for the stop diagnostic.

| Model | Whole set exact +1 | Whole set exact +2 | Emerging hits / calls +1 on alternates | Lost hits / calls +1 on alternates |
|---|---:|---:|---:|---:|
| Persistence | 17/79 | 15/79 | 0/0 | 0/0 |
| Free source | 29/79 | 28/79 | 4,455/4,567 | 1,180/1,180 |
| Other packets | 19/79 | 0/79 | 4,455/5,055 | 1,180/1,330 |
| Source and packets | 0/79 | 0/79 | 4,414/7,246 | 1,264/1,785 |
| Source and NNI | 8/79 | 0/79 | 4,455/4,731 | 1,180/1,306 |
| Source and A18 | 68/79 | 46/79 | 4,455/4,455 | 3,206/3,307 |

At +1 the alternates had 4,471 emerging and 3,206 lost blockers.
At +2, A18 caught all 4,455 emerging blockers with the correct gaps and
avoiding counts, and 3,226 of 3,230 losses with 4,763 calls. The selected
paths had **zero** emerging blockers at either horizon. Their whole sets
were exact on 9/10 then 6/10 using A18, versus 4/10 at both horizons
with persistence. See [families](A27-B27/b27-block-families.tsv),
[probe sizes](A27-B27/b27-block-probes.tsv) and the
[checkpoint census](A27-B27/b27-block-checkpoints.tsv).

The [donor comparison](A27-B27/b27-block-donors.tsv) shows that the
A18 proposals matched all 20 physical scores but only two donor trees.
At +1, the selected menus gained 162 rights versus 172 proposed, with
just 34 shared. Groups 5 and 6 accounted for all overlap. Among the
remaining groups 52/63 receiver families matched exactly. Blocker
families record optional choices. Exact family agreement is compatible
with different mandatory splits and winner identities.

[Opening-ban forecasts](A27-B27/b27-block-forecast.tsv) show where the
signal failed. On alternates A18 got 2,033/2,039 changed gaps exactly
right at +1, with six wrong new values and 648 false alarms. At +2 the
corresponding counts were 2,557/2,606, 49 and 641. By the stop every
model missed the correct gap on every infeasible-to-positive transition
(147 alternate, 20 selected). No model recovered a complete terminal
family. With A18 the 725 correctly forecast emerging alternate blockers
at stop came from only three groups. A useful next test would roll the
probe forward after each real donor and reserve extra search for newly
feasible replacements.

### Stress checks

On the historical [T26 group 4 alternate 2](A27-B27/b27-block-stress.tsv)
the free source found all 64 finite triples and their gaps, yet missed
all avoiding counts at both steps. A18 recovered every gap and count,
despite sharing only 4/20 and 7/38 actual grants. This case was chosen
after observing its finite replacements and is a retrospective check.

The [literal controls](A27-B27/b27-block-controls.tsv) enumerate all
four- or five-tip named trees, score with Sankoff vectors and branch
directly on missed winning trees. The 140 menus include incomplete grants,
a mandatory clade losing independence, changing incidence classes,
finite width-four bans and destructive width-five bans. Each deletion
query was checked against literal survivors.

## Reproduction

Use a C++20 compiler and the historical Python test environment.
The standard T27 driver runs the freeze between opening and continuation.
For a replay against archived donors, use a fresh output directory with
the following commands.

```bash
export PYTHON=/tmp/st34/venv/bin/python
data=$HOME/github/ogi-phylo-results
live=$data/larch3-A27-B27.vrbzyRru/temporal
out=$(mktemp -d)
run=tests/topology_family/b27_block.sh
bash "$run" --freeze "$data" "$live" "$out"
bash "$run" --continue "$data" "$live" "$out" "$out/tables"
bash "$run" --check "$data" "$live" "$out" "$out/tables"
```

The original [freeze](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/packets/frozen/freeze.sha256)
has digest `8c715be43686787e624814cbe29cf61c055dc7e6ab9deaa3ca386c665a64a41f`.
T27 bound it in its prospective receipt before generating wave two.
The [manifest](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/packets/manifest.sha256)
has digest `bf56565de4482a6614d2d26c625c080ed84d06f2c260eef61d6777cb29fe14f1`.
The check recomputes tables and validates input and receipt pins. The
continuation performs the full chart and native cross-checks.
