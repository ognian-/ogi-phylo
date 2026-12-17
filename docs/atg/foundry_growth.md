# Discovery, retention and d7 survivor separation

**Two separately verified v5 receipts recover the d7 optimum of 4,247.** The
last step uses the parity of the residual cost equations. A two-character
search found the only violated row for one new 4,246 assignment. Removing
that row allows the assignment to survive the other 114,328 inequalities. We could have
identified this row immediately on the original assignment by inspecting
pairs that neither individual character explained.

D7 already has a [verified optimum of 4,247](reach_bridge.md). The question
is whether earlier projections and newly computed constraints can recover
it. Every comparison uses the [same cold histories](active_growth.md).
The planning runs know the widths that worked in earlier studies.
The inputs exclude the historical closing rows and their packing.
The historical score sets a benchmark and receives no credit as a new gain.
The full rediscovery is targeted. It combines saved cold native runs,
offline search and LP fitting, then checked native publication. Cold
network strengthening alone verified 4,245.

## Crossed controls on fixed catalogues

The [catalogue builder and checker](foundry_growth.py) require a shared
32,239-row prefix up to shifting of cut ordinals. All new rows are compared
as literal matrix and recipe pairs. Of 9,162 direct discoveries and 9,120
probe discoveries, 1,336 coincide. A capped mixture keeps those common
rows, then takes the first 3,892 unique rows from each side, ordered by
SHA-256 of the recipe. A larger control includes all 16,946 distinct rows.
The mixture fixes output size. It uses both discovery runs, so it has no
claim to equal discovery time.

The columns use the old direct mask, the old probe mask, the union of
these masks and all rows. Mask entries are matched by exact identity.
Unavailable discoveries are dropped. Thus the original direct programme
keeps 1,061 rows on its own catalogue and only 804 on the probe catalogue.
The crossed masks diagnose dependence on branch-specific rows. Their
selection was fixed before transferring to the new catalogues.

Each cell shows the independently refitted, unrounded packing objective.
The checker reconstructs an exact feasible packing and a nonnegative
rational cover by integer arithmetic. Both endpoints differ from the
displayed number by less than 0.000002. Numerical refits are used to
propose the two certificates. Receipt verification is separate.

| Discoveries | Direct mask | Probe mask | Either mask | Full catalogue |
|---|---:|---:|---:|---:|
| Direct | 4,235.214382 | 4,103.451646 | 4,235.483887 | 4,237.032883 |
| Probes | 4,098.536550 | 4,234.696750 | 4,235.128831 | 4,237.282319 |
| Capped mix | 4,163.420913 | 4,174.224722 | 4,222.867283 | 4,237.754755 |
| Union | 4,235.214382 | 4,234.696750 | 4,238.771287 | 4,241.619319 |

Three effects are independently visible. Direct wins under each
generator's own compact selection. Probes win under complete retention.
A mixture beats both full catalogues at the smaller output quota, even
with a hash as the tie breaker. On the union, the 1,687-row merged
active set beats either individual full catalogue but leaves another
2.848 points in its own dormant rows. Frozen masks restrict the LP only.
Archived primitive recipes required to prove a selected cut stay available
for verification even if those primitives receive zero mass.

## Native controls on the wider checkpoint

All controls reopen the same 71,086-row checkpoint and 1,038 active rows.
The premise is 4,208. Each command has a 240 billion work cap, 4 GiB
tracked memory, 440 seconds and 8,192 pivots. The cold branch uses only
the all-zero site placeholder. Targeted branches supply the [previously
published 4,246 assignment](active_growth_cross.py) covering all eleven
d7 archives. No assignment is used as proof. The public verifier and a
separate arithmetic audit rechecked the resulting receipts.

| Condition | Probes | Rows raised | Direct hits | New equivalent rows | Native charge | Verified |
|---|---:|---:|---:|---:|---:|---:|
| Cold network | 1,308 | 85 | n/a | 0 | 4,244.27020645 | 4,245 |
| Targeted network | 1,308 | 85 | 0 | 0 | 4,244.27020645 | 4,245 |
| Targeted network plus equivalents | 1,308 | 85 | 0 | 3 | 4,244.79782367 | 4,245 |

The width cap was 32, the probe count allowed a complete scan of eligible
rows and the per-probe allowance was two million work units. Of the 1,308
attempts, 102 reached that work limit and three hit a structural cap.
The target influences priority. A complete scan with equal per-row caps
limits the opportunity for priority to matter. None of the 85 raised
rows entered the active set. All refits reached their pivot limit, so
the changes in charge also include numerical path effects.

The two labels 14 and 17 have identical observations up to permutation
of the states, with the reference included. The challenger charges them
one and zero. Three tight rows at zero-based primitive ordinals 45,235,
48,566 and 68,553 remain valid after replacing site 14 with 17. This
directly excludes the assignment. The native implementation also
canonicalizes equal-price ties. The offline ablation changes only the
strictly cheaper class. Consequently the three resulting recipes differ
in two tie substitutions between the two experiments.

## Which missing constraints should we look for?

A perfect binary site requires a split. For each binary site with zero
excess in the challenger, orient its split away from the reference.
The resulting clades must form a laminar family if one topology can
realize the assignment. The initial challenger yields 649 informative
binary sites in 84 such classes. These clades define an unresolved tree.
They are **conditional evidence for search**. Every proposed inequality
is subsequently repriced on all 106 terminals without assuming any
clade is mandatory.

The [single-character search](foundry_growth_backbone.py) computes
the least cost of a focal character on any refinement of this tree.
At a polytomy, each child supplies the set of its optimal attachment
states. Choose a minimum number of states meeting all those sets.
Connecting the chosen states costs their number minus one. The union
of all minimum choices gives the possible optimal attachment states
for the parent. To see the lower bound, a solution that does not
meet a child set pays at least one extra change there. One can add
a state hitting that child for the same cost. For attainability,
group children by a chosen optimal attachment state, then connect
the state groups.

| Focal site | Challenger cost with singleton | Minimum given the splits | Witness width | New excess debit |
|---|---:|---:|---:|---:|
| 4,840 | 10 | 11 | 11 | 10 |
| 4,906 | 7 | 8 | 8 | 7 |
| 8,684 | 9 | 10 | 9 | 8 |
| 8,981 | 12 | 13 | 13 | 12 |
| 15,511 | 7 | 8 | 8 | 7 |

For each violation, delete clades greedily while the conditional
contradiction survives. Repeat in five orders and vary the site chosen
within each surviving class. Every resulting support here gave a direct
all-terminal occupancy inequality excluding the assignment by one.
This last property is checked separately and need not follow from the
conditional tree argument. A new exact 4,246 assignment to the pooled
system with the three substitutions still violated the four focal
tests other than site 8,684. This supplied another twenty supports.

## Compound labels and an exact search over clade subsets

The [pair driver](foundry_growth_pair.py) replaces a single state by
a pair of states. The [subset DP](foundry_growth_pair.cpp) supports up
to sixteen such compound labels. Cutting a subset of the forced clade
edges partitions the tree into regions. Each nonempty region is
identified by a distinct bit pattern on the chosen splits. Let
\(M_v\) be the set of focal labels of terminals in region \(v\),
possibly empty. If there are \(c\) cuts, the number of observed words
is \(\sum_v |M_v|\). After subtracting one and the \(c\) binary
singleton costs, the budget left for focal costs is exactly
\(\sum_v (|M_v|-1)\). This identity includes empty regions with
contribution minus one.

For a processed subtree, retain the best score for each exposed label
set. Cutting off a child pays its own best score and exposes none of
its labels. Keeping the edge adds that score plus one minus the number
of labels shared with the parent region. A child state that is below its
best by at least one can be replaced by a cut. So can a merge sharing
a label. In both cases the cut makes the exposed set smaller, which
cannot make a later merge worse. This leaves only disjoint merges of
optimal child sets. After traceback, a boundary sharing exactly one
label can be removed at no loss. The code counts offers before and
after the native width cap of 32. Every successful support here fit.
No truncation occurs within the DP on this dataset.

| Challenged 4,246 assignment | Positive informative focal sites | Singles and pairs | Violated proposals |
|---|---:|---:|---:|
| Previous joint | 775 | 300,700 | 2,711 |
| Repaired after equivalent substitution | 775 | 300,700 | 2,133 |
| Repaired after single-character pricing | 772 | 298,378 | 1 |

The final assignment is particularly informative. **All individual
focal characters passed.** The only violating pair was sites 2,629 and
13,871. The resulting valid inequality is

\[
 x_{107}+x_{935}+x_{2629}+x_{3253}+x_{13871}\ \geq\ 4 .
\]

The left-hand side is three on that assignment. Without this specific
row, the assignment satisfies the entire expanded catalogue, including
the other pair discoveries. Thus this constraint is necessary for
excluding that challenger in this catalogue. It was already
among the offers at the original challenger and the alias repair.
The third challenger isolates its value.

**A simpler ranking rule would also have isolated it.** For each assignment
remove every offered support involving any positive-price character that
already failed on its own. Exactly one proposal survives in each of the
three scans. The proposal is identical in all three. This retrospective
test identifies a useful baseline for future search. Its precision off d7
is unknown. It also suggests a role for higher-order discovery focused on
what singleton tests leave unresolved. Additional representations
or equivalent supports can supply alternatives. Candidate selection used the observations and
checked assignments. It did not use the optimal tree or its proof.

## Finite LPs and parity

The [assembly code](foundry_growth_target.py) preserves the 71,086-row
wider archive first. It remaps cut dependencies by literal primitive
identity and unions the eleven earlier cold histories. The
[application script](foundry_growth_apply.py) appends only independently
rechecked positive-debit rows that reject the specified assignment.
We solved the full covering LP at each stage, saved a verified
nonnegative packing by clipping the proposed weights, then rounded
fractional covering coordinates with a small integer programme.
Every resulting integer vector was retested against every row.
A vector gives a ceiling on what the finite inequalities can imply.
It need not come from a topology.

| Input | Rows | Unrounded LP, approximately | Integer cover |
|---|---:|---:|---:|
| Wider plus three substitutions | 71,089 | 4,245.0 | 4,246 |
| Pooled plus three substitutions | 110,597 | 4,245.0 | 4,246 |
| Wider plus 25 standalone focal rows | 71,111 | 4,245.0 | 4,246 |
| Pooled with substitutions plus 45 focal rows | 110,642 | 4,245.1 | 4,246 |
| Previous stage plus 3,687 distinct pair offers | 114,329 | 4,246.0 | 4,247 |

The width-limited probes, single-character proposals, pairs, aliases
and LP fits belong to distinct controls. The 25-row standalone rerun
used the old active mask augmented with those offers and no warm prices.
Its converged native charge was 4,244.89873047, verifying 4,245.
The 45-row pooled fit supplied a warm charge of 4,245.0999996792 and
verified 4,246. Pair pricing raises the rationally checked lower
endpoint to 4,245.9999996499 and its rational upper endpoint is
exactly 4,246. Even an exact optimum of that packing alone cannot
verify 4,247.

Let \(y\) be feasible weights on integer-scaled rows
\(Ax\geq b\), \(c\) the site cost vector, and
\(s=Ax-b\geq0\) integral. The residual after charging
\(L=3076+y^Tb\) is

\[
(c-A^Ty)^Tx+y^Ts .
\]

All prices in this expression are nonnegative. At a score of at most
\(\lceil L\rceil\), any variable costing more than
\(g=\lceil L\rceil-L\) must vanish. Reduce the remaining columns of
\([A\ -I]\) modulo two. If they cannot span \(b\), some more
expensive variable must be positive. The minimum price strictly
greater than \(g\) therefore gives a valid additive lower bound.
This test deliberately includes ties in the cheap set.

The [independent audit](foundry_growth_parity.py) constructs a witness
in the dual space. It finds a subset of rows whose right-hand sides sum
to an odd number and whose coefficients cancel modulo two on every
cheap variable. It then checks those sums directly on every variable,
including every slack. It reconstructs the packing from the public v5
receipt separately from the bank computation. This test proves a
sufficient price increase and does not compute the exact minimum
residual.

| Packing | Paid rows | Witness rows | Gap to 4,246 | Valid extra | Rounded endpoint |
|---|---:|---:|---:|---:|---:|
| Pair catalogue | 1,070 | 505 | 0.0000003501 | 0.0000075873 | 4,247 |
| Equivalent-site extension | 988 | 449 | 0.0000002946 | 0.0001147748 | 4,247 |

The [equivalent-site extension](foundry_growth_close.py) tests
sensitivity to how representative sites are chosen. It imports the
other eleven members of the five-site support's twelve-member orbit
and reruns the LP on a subset initialized with the old paid rows and
the eleven offers. Up to 400 violated dormant rows are added after a
round. The resulting 1,903-row fit gives an independent sufficient
packing. Its upper certificate pertains only to that subset.

## Native publication and replay

We restricted each successful ledger to the initial premises, paid rows
and ingredients of paid cuts. The [native runner](foundry_growth_native.py)
converts the rational weights to the original row scales and passes
them as an untrusted WARM1 file. It requests one numerical pivot.
The solver checks the supplied packing independently of the refit.
The native trellises reached their state caps. Using
`--residue-threshold` recovers the actual parity bonus in both runs.

| Receipt folder | Imported rows | Active | Metered work | Fresh verification | Lower |
|---|---:|---:|---:|---:|---:|
| `no-threshold` | 20,895 | 1,179 | 29,037,778,357 | 1,754,502,790 | 4,246 |
| `threshold-paid` | 20,895 | 1,179 | 34,273,604,593 | 6,941,958,449 | 4,247 |
| `threshold-orbit-paid` | 20,808 | 1,074 | 27,778,066,739 | 5,959,092,426 | 4,247 |

The first two runs used byte-identical banks, active indices, sources,
premises and weights. Both obtained the same charge before the parity
test. Six attempted trellises reached their caps in each run. Enabling
the threshold check accounts for the one-point difference. The first
successful packing pays six of the pair offers and nine standalone
focal rows. The five-site row at ordinal 110,376 receives unit mass.

The negative checks increase just the extra numerator, from 75,873
to 75,877 and from 286,937 to 286,939 respectively. Each altered
fraction stays reduced and still rounds to the same endpoint after
addition. Both native replays returned `status=invalid`, `accepted=0`
and code 2.

Native work here covers issuing the three receipts, excluding historical
discovery, offline pricing, numerical fitting and fresh checks. Each
receipt proves a global lower bound against the d7 observations. The
source alone has score 4,291. The separate historical witness of 4,247
is needed to identify the optimum. The independently recovered lower
bound therefore leaves the historical record unchanged.

## Reproduction

Run from the repository root with the archived active and foundry
studies as siblings. The commands below use the original foundry root
for inputs and a fresh study directory for reruns. The Python environment
needs NumPy, SciPy and the existing ATG readers. Numerical LP solvers can
choose different optima. The archived `caps.json` files permit exact
rechecking independently of pivot choices.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
D=docs/atg
V=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
B=$V/release/latest/bin/larch3
W=$V/growth
for run in threshold-paid threshold-orbit-paid
do
  python -B "$D/foundry_growth_native.py" "$W" "$B" "$run" --check
  python -B "$D/foundry_growth_native.py" "$W" "$B" "$run" --mutate
done
python -B "$D/foundry_growth.py" "$W" --check
python -B "$D/foundry_growth_target.py" "$W" --alias --merge --check
python -B "$D/foundry_growth_apply.py" "$W" joint --base pool/alias \
  --extra pool/alias/integer-cover.txt --solve --check
python -B "$D/foundry_growth_apply.py" "$W" jointpairs --base joint --pairs \
  --extra pool/alias/integer-cover.txt --extra joint/integer-cover.txt --solve --check
python -B "$D/foundry_growth_close.py" "$W" --check
python -B "$D/foundry_growth_parity.py" "$W" jointpairs paid --check
python -B "$D/foundry_growth_parity.py" "$W" orbit orbit-paid --check
```

For fresh production, use the same environment and paths.

```bash
W=$(mktemp -d "$V/repeat.XXXXXXXX")
python -B "$D/foundry_growth.py" "$W"
python -B "$D/foundry_growth_target.py" "$W" --alias
python -B "$D/foundry_growth_target.py" "$W" --alias --merge
python -B "$D/foundry_growth_backbone.py" "$W" --reps 5
python -B "$D/foundry_growth_backbone.py" "$W" --reps 5 --extra pool/alias/integer-cover.txt
python -B "$D/foundry_growth_apply.py" "$W" laminar --solve
python -B "$D/foundry_growth_apply.py" "$W" joint --base pool/alias \
  --extra pool/alias/integer-cover.txt --solve
g++ -std=c++20 -O3 "$D/foundry_growth_pair.cpp" -o "$W/pair"
python -B "$D/foundry_growth_test.py" "$W/pair"
python -B "$D/foundry_growth_pair.py" "$W"
python -B "$D/foundry_growth_pair.py" "$W" --extra pool/alias/integer-cover.txt
python -B "$D/foundry_growth_pair.py" "$W" --extra joint/integer-cover.txt
python -B "$D/foundry_growth_apply.py" "$W" jointpairs --base joint --pairs \
  --extra pool/alias/integer-cover.txt --extra joint/integer-cover.txt --solve
python -B "$D/foundry_growth_close.py" "$W"
python -B "$D/foundry_growth_parity.py" "$W" jointpairs paid
python -B "$D/foundry_growth_parity.py" "$W" orbit orbit-paid
N=$D/foundry_growth_native.py
python -B "$N" "$W" "$B" cold --connectors --networks 32 100000 2000000
python -B "$N" "$W" "$B" target --point --connectors --networks 32 100000 2000000
python -B "$N" "$W" "$B" equivalent --point --connectors --networks 32 100000 2000000 --equiv 65536
python -B "$N" "$W" "$B" backbone --base laminar --connectors --pivots 26000
python -B "$N" "$W" "$B" witness --base joint --warm --active '' --pivots 1
python -B "$N" "$W" "$B" no-threshold --base paid --warm --pivots 1
python -B "$N" "$W" "$B" threshold-paid --base paid --warm --pivots 1 --threshold
python -B "$N" "$W" "$B" threshold-orbit-paid --base orbit-paid --warm --pivots 1 --threshold
```

The archived network controls used the development network and combined
binaries. They were checked again with the installed verifier. Each
command directory records the exact executable hash, flags and input
hashes. The [small independent tests](foundry_growth_test.py) compare
150 polytomy scores with state-subset enumeration and 450 single or
paired optima with exhaustive enumeration of all clade subsets.
