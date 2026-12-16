# Which tied parent opens a useful continuation?

[Enumeration plan](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/plan.json) · [Frozen proposals](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/lock.json) · [Forecasts](reach_spectral.md) · [Verified branches](reach_panel.md)

The unit of choice is a pair of physical donors. The first is a different tree tied with the incumbent. The second is a strict improvement reached from that tree. We price both with free ancestral states and the fixed reference edge. We retain separate parent records even when their best children coincide, because admitting a parent changes the grammar.

## The common menu

On each ordered post-wide checkpoint, [enumerate](reach_temporal.py) all rooted nearest-neighbor interchanges (NNIs) and retain distinct equal-cost parents. Canonicalize by sorting the two children recursively by their Python representations. The lexical parent rank determines its ID, starting at `p000`. On each parent enumerate **every improving NNI and every improving reply on the resulting child**. Stop after the first improvement if no reply improves it. Keep the cheapest terminal tree per parent, breaking ties by canonical tree order. A parent without a strict first step supplies no offer.

| Population | Discovery 7719316 | Fresh 7719317 |
|---|---:|---:|
| Binary incumbents out of 64 | 63 | 63 |
| Founders with an offer | 62 | 63 |
| Equal-cost parents | 440 | 482 |
| Parents with a strict continuation | 432 | 474 |
| Improving first actions | 2,235 | 2,730 |
| Improving replies | 10,713 | 15,719 |
| Terminal paths including early stops | 10,741 | 15,763 |
| Distinct terminal trees within founder, summed | 6,804 | 9,883 |
| Distinct quoted children within founder, summed | 425 | 469 |
| Enumeration CPU seconds | 3.141 | 4.332 |
| Physical donor preparation CPU seconds | 79.845 | 91.847 |
| Combined elapsed seconds | 42.777 | 49.232 |

The [prior](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/prior/cases.tsv) skips nonbinary test-062. Test-061 has no improving continuation. The [fresh](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh/cases.tsv) cohort skips nonbinary test-034. Ordinary search supplies its policy outcome. The 62 historical neutral file hashes [all match](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/prior/link.tsv). The historical exclusions changed four children, costing 2, 3, 1 and 1 on test-017, 034, 042 and 051. Historical training keeps the original paid outcomes. Neither menu excludes a prior nomination.

CPU figures sum worker process time across two lanes. Enumeration includes literal validation. Donor preparation includes exact relabeling, serialization, readback and hashing of **both** proposals for **every** eligible parent. Elapsed time spans both lanes through table publication. These external costs are separate from native admission, proof and search work. A production selector could score all candidates first and serialize only the chosen pair. The experiment paid for all pairs to measure regret.

The [parent](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh/parents.tsv), [first action](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh/arcs.tsv) and [reply](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh/replies.tsv) tables are joined by founder, parent ID and named first split. A split is the inserted rooted clade, with bits in sorted tip order. Site masks are decimal bitsets in alignment order, lowest bit first. On the actual child, the new clade carries a set of possible reference sites and a set of possible alternate sites. A site in both is ambiguous. These panels have complete biallelic observations. The new clade's masks are subtree minima before the exterior message. Root changes compare the first child to its neutral parent, with `parent_flip` the count and `child_flip` the affected sites. Zero reply fields mark an early stop. No forecast fixes an internal state.

An [independent audit](reach_temporal_validate.py) rescored every neighbor, including non-improving ones, without relying on the original local quartet screen. It compared all split keys, prices, masks, canonical winners and path counts. Four-state Sankoff prices and physical readback agreed on all 906 parent and child pairs. The [branch audit](reach_panel_audit.py) separately checks live admissions.

## What sharing a split preserves

On the fresh cohort, 386 first actions offered a split unavailable as a strict improvement directly on the incumbent. Another 227 offered an incumbent split at a changed gain. Of 686 distinct founder and split combinations, 388 were reachable from more than one neutral parent.

The [overlap audit](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/fresh-overlap.tsv) compares 7,701 unordered pairs of parents at the same reachable first split. A pair contributes once per split it shares. The [exterior message](reach_temporal_exterior.py) starts at the fixed reference and folds in the sibling at each step from root to contact.

| Difference at a shared first split | Pair occurrences |
|---|---:|
| Inner possible states | 1,014 |
| Inner possible states disjoint at some site | 15 |
| Exterior possible states | 2,833 |
| Exterior possible states disjoint at some site | 7 |
| Immediate gain | 1,445 |
| Best total gain with reply | 3,081 |
| Set of legal improving reply splits | 5,808 |
| Set of improving reply splits with their gains | 6,000 |

Hard conflicts are rare here. Most local context differences appear in **which transitions the split makes possible**. A follow-up operator should compare full legal reply sets and changed ambiguity, keeping the parent and child indices. Pair counts describe overlap and carry no independence assumption.

## Can a richer signature distinguish the paid outcomes?

This exploratory [collision analysis](reach_temporal_alias.py) starts after dispatch. The [diagnostic plan](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/diagnostic-plan.json) and derived escape features preceded reading the continuation table. The original prediction lock is unchanged.

Two proposals collide if they share a founder and the same specified signature. Each row, from named first splits through terminal gains, adds information to the preceding representation. The quote alone is a separate baseline. A class groups interchangeable records **only with respect to the listed features**.

| Signature | Classes among 474 offers | Pairs | Different score after 2 jobs | After 4 | After 8 |
|---|---:|---:|---:|---:|---:|
| Quote alone | 174 | 853 | 228 | 312 | 362 |
| Named first splits | 307 | 296 | 36 | 49 | 74 |
| Add first and best two-step gains | 326 | 249 | 11 | 19 | 37 |
| Add number of improving replies | 337 | 213 | 1 | 2 | 11 |
| Add inner masks | 343 | 202 | 1 | 1 | 9 |
| Add sites where the root mask changes | 345 | 198 | 1 | 1 | 7 |
| Add exterior masks | 349 | 193 | 1 | 1 | 7 |
| Add every reply split, gain and both masks | 350 | 190 | 1 | 1 | 7 |
| Add the neutral root and its new clade's two masks | 355 | 176 | 1 | 1 | 1 |
| Add immediate strict split gains on the quoted terminal | 357 | 174 | 0 | 0 | 0 |

All 190 pairs sharing the entire strict two-step profile have distinct nominated trees. The number of replies already separates most score disagreements in this panel. Every remaining pair with the richest signature has identical score trajectories at the sampled checkpoints and **different work**. This describes the [observed collisions](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/collisions.tsv). Agreement on the repeatedly observed classes says little about extrapolating to singletons.

### Does another neutral step expose future value?

On each quoted terminal compute the best and total immediate improving NNI gains. Also try every tied NNI. For each newly reachable improving split absent from the immediate menu, keep its largest gain across those ties. The exploratory preference was for greater summed gain on newly opened splits. Of 190 pairs sharing the two-step profile it only distinguished **two**. One had equal scores after eight jobs and one went in the opposite direction.

For the 853 equal-quote pairs, the [comparison](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/preferences.tsv) awards positive savings when the preferred branch has lower cost. Abstentions contribute zero. Average this signed difference within founder, then average the 63 founders with equal weight. The intervals resample whole founders 10,000 times and are descriptive. No tuning or multiplicity correction was applied.

| Prefer the greater value on the quoted terminal | Savings at 2 jobs | At 4 | At 8 | 95% interval at 8 |
|---|---:|---:|---:|---:|
| Best immediate gain | 0.238 | 0.333 | 0.036 | −0.178 to 0.244 |
| Sum of immediate gains | 0.265 | 0.427 | −0.114 | −0.531 to 0.247 |
| Sum of best newly opened gains | −0.061 | −0.183 | −0.196 | −0.579 to 0.157 |
| Number of newly opened splits | −0.022 | −0.094 | −0.131 | −0.544 to 0.241 |
| Best gain with zero or one tied step | 0.077 | 0.072 | −0.142 | −0.384 to 0.091 |

The immediate sum won 242 and lost 39 comparisons at four jobs. By eight jobs it won 157 and lost 148. The gains across splits can conflict and cannot be booked together. The early forecast loses its advantage across the schedule change. Measuring how many new options a tie opens gave little guidance about which ones later jobs would actually use.

### Repeated tip observations explain many ties

A post hoc [symmetry audit](reach_temporal_symmetry.py) replaced terminal names by observed sequence labels, sorting children recursively. The 174 indistinguishable pairs above coincide exactly with the pairs for which both neutral and quoted topologies have identical colored representations within founder. This first check permits separate relabelings of the two trees. The [joint check](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/symmetry-joint.tsv) also tests the same permutation on both trees, then requires it to preserve the starting topology. The audit enumerates tiny permutation groups and caps their size at 4,096.

All 174 pairs pass even the last check. This leaves 357 classes across 474 offers. Native continuation work differs in every pair by at most 16,870 units.

Looking only at the quoted child, recursively collapsing a pair of identical sequence leaves to one gives [223 matching pairs](../../../ogi-phylo-results/atg-reach.AOhb4FEy/temporal/symmetry.tsv) with zero terminal score differences and 223 work differences. This synthetic generator deliberately repeats observations on its anchor tips. The same correspondence could fail on new inputs or longer runs.

A useful next test would share the **score forecast** across a class of equivalent observations, keep the full named productions and forecast **work** separately. Give each class one vote when fitting or smoothing the incidence graph. Check whether eliminating duplicate votes helps on held families, including inputs without anchor repeats. Validate the most economical physical representative and a random representative before considering any pruning. Preserving one witness topology does not establish a symmetry of the grammar, scheduler or proof.

## Reproduction

Run at repository root with the archived rosters, study outputs and generated inputs. The first two commands after the unit tests regenerate every physical pair in temporary storage and compare against the original. The remaining diagnostics verify the coverage, masks, exploratory profiles and subsequent scores. The secondary analysis reads the paid table only at grading or symmetry analysis.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-reach.AOhb4FEy
python -B -m unittest discover -s docs/atg -p 'reach_temporal_test.py'
python -B docs/atg/reach_temporal.py "$Q" --check
python -B docs/atg/reach_temporal.py "$Q" --fresh --check
python -B docs/atg/reach_temporal_validate.py "$Q" --check
python -B docs/atg/reach_temporal_exterior.py "$Q" --check
python -B docs/atg/reach_temporal_alias.py "$Q" --check
python -B docs/atg/reach_temporal_alias.py "$Q" --grade --check
python -B docs/atg/reach_temporal_symmetry.py "$Q" --check
~~~
