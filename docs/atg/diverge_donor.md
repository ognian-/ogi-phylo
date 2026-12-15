# When can one donor separate two optimal topology sets?

**A common donor can separate equal winning sets only through a difference in the physical choices it opens.** On 380 archived prefixes, the check below rules out that change in 689,296 of 726,350 matched comparisons with identical winning sets (94.9%). The example has a particularly strong dependence on whether the donor shares the stored parent label. This is a result about finite menus before search. Predicting a particular native witness also requires its tie rule.

[Feature implementation](diverge_donor.py) · [Independent checks](diverge_donor_test.py) · [Probe statistics](../../../ogi-phylo-results/atg-diverge.J37CS3H5/donor/coverage.json) · [Admission check](../../../ogi-phylo-results/atg-diverge.J37CS3H5/donor/gate.json)

## The one-parent update

In the [physical family](realize_trials.md), a rooted topology is a word consisting of one of two named anchor partitions and eight bits choosing triplet cherries. Distinct words have distinct named clade sets. At a fixed partition and **exact** stored parent genome, each slot can take any value present at that key. The union of these products is the legal support, deduplicated by topology. Score a complete word $w$ by $c(w)$, the sum of its four-state Sankoff minima over original sites with a fixed reference edge. Stored labels constrain which words are available. Ancestral states are optimized anew on each chosen word. [The message table](geo_hull.py) evaluates all 512 words and supplies an optimal parent genome for each.

For action $a$ let $S_a$ be the legal support and $W_a=\arg\min_{w\in S_a}c(w)$. One arriving literal with parent key $h$ adds one product $P_{a,h}$, formed by adjoining its values to the prior slot masks at that key. The donor itself supplies a complete word if the key is new. The post-arrival minimizers satisfy

$$
W'_a = \arg\min_{w\in S_a\cup P_{a,h}} c(w)
     = \arg\min_{w\in W_a\cup P_{a,h}} c(w).
$$

Every omitted old word costs strictly more than an old minimum that remains feasible. Consequently, if $W_a=W_b$ and the enlarged masks coincide, the two new winning sets are equal. The same conclusion holds when both product minima exceed the common old minimum. A product tying that minimum can still enlarge the winning set. In a larger grammar the argument requires a certified description of **every newly legal word** and unchanged scores for prior words. Changes to lower subgrammars may require propagating updates through many parents.

The [independent enumerator](diverge_donor_test.py) recomputed the affected product separately for every action and matched all 228,000 reduced winner sets against full recomputation. Of 1,254,000 comparisons of two actions under the same arrival, 726,350 started with equal winning sets.

| Arriving parent | Equal before | Equal enlarged masks | Both worse, masks differ | Need further comparison | Different sets after | Disjoint after |
|---|---:|---:|---:|---:|---:|---:|
| Freely optimized | 363,175 | 361,082 | 1,787 | 306 | 81 | 43 |
| Grafted to prior label | 363,175 | 299,834 | 26,593 | 36,748 | 16,742 | 9,013 |

These are unweighted counts, including repeated physical labels under different generator choices. The two middle exclusion checks are mutually exclusive. Different sets can still produce identical selected trees, and identical nonsingleton sets can have different selected trees.

## Conditional probes and ambiguity

Each action and hold faces the same hypothetical arrival in a comparison. The [generator](realize_trials.py) chooses a root uniformly, samples two distinct exposed missing rights there, flips the corresponding bits of that root's earliest prefix word, and uses either its template's parent genome or the new optimum with equal probability. Free assignments prefer the reference on a tie, then the earliest DNA base. The code derives exposed slots from the prefix trees themselves. Five and six missing slots give 50 scenarios with weights $1/(4\binom{m_r}{2})$. Equal free and grafted genomes retain the mass of both possibilities. No case identifier, continuation seed, next donor, realized winner or search outcome enters these calculations.

For a fixed scenario write $A,B$ for the complete two winning sets. The probability of topology disagreement under any rule selecting an optimum is bounded below by the indicator that $A\cap B$ is empty and above by the indicator that $|A\cup B|>1$. Average the indicators over the donor law for the **disjoint** and **possible** controls. These bounds condition on the specified arrival distribution. They are unrelated to all-topology parsimony score bounds.

**Race** uses one shared uniformly random ordering of all words to break ties. The first element of $A\cup B$ is uniform there and selects the same winner precisely when in $A\cap B$. The probability of disagreement is therefore

$$
1-\frac{|A\cap B|}{|A\cup B|}.
$$

**Sticky race** first restricts each arm to co-optima present at the earliest admission attaining its final minimum. Sequential admissions include the intermediate state of a split package. An arrival that ties the incumbent keeps the incumbent set. Independent uniform draws instead give $1-|A\cap B|/(|A||B|)$. The **soft** control gives each legal word a shared exponential clock of rate proportional to $2^{-c(w)}$. The earliest clock in the support union is sampled in proportion to its rate, giving a weighted Jaccard distance on all legal words. This last control can select a suboptimal topology. The [deterministic selection model](diverge_exact.py) addresses the separate question of which tie rule matches native selection.

For successive comparisons under the same order, denote the old pair's intersection and union by $I,U$, the new ones by $J,V$, and their agreement probabilities by $p,q$. Condition on the first element of $U\cup V$. It settles both agreements if it is in both intersections. If it is exclusive to one union and settles that pair in agreement, the other union still has uniform order. Hence the probability of agreement at both stages is

$$
b=\frac{|I\cap J|+|I\setminus V|q+|J\setminus U|p}{|U\cup V|}.
$$

Splits and merges have probabilities $p-b$ and $q-b$. Conditional split divides by $p$ when positive. A zero value when $p=0$ is a sentinel identified by the current race probability of one. The tests independently enumerate all 120 word orders for 792 synthetic transitions.

## Reading the feature blocks

Each matrix uses the upper triangle of the twelve actions in [the fixed order](survive_predict.py), including hold. Swapping the two endpoints leaves every feature unchanged.

* **Current** has 21 columns. Alongside the tie controls it records unequal prices, absolute gap, disjoint or differing outcomes on score ties, root competition, ambiguity, support distance, regret of the cheapest common legal word against the better price, sorted immediate gains against holding, and sorted runner-up gaps. The runner-up is a distinct topology, with zero gap on a tie.
* **Probe** has 24 columns. Integrate the 17 shared controls over the arrival law, then retain split, merge and conditional split rates, separate race means for grafted and free donors, the absolute contrast between roots, and race dispersion.
* **History** has 24 columns. Apply the known offer to the two earlier measured prefix slices and retain each slice's disagreement, ambiguity and support summaries with the changes to the succeeding slice. This is a retrospective measurement at decision time. The later offer menu was unavailable at the earlier clocks.

For topology geometry, each uniform winner distribution gives nine binary marginal probabilities. If two such vectors are $u,v$, their expected half rooted Robinson–Foulds distance under independent sampling is $\sum_i d_i(u_i+v_i-2u_iv_i)$ with weight one on each cherry and two on the root bit. Subtracting half the within-arm mean distances yields $\sum_i d_i(u_i-v_i)^2$. This removes ambiguity within both arms while retaining their marginal disagreement. Different joint distributions can still have equal marginals. The complete-set race tracks the distinction.

## Prefix-only sensitivity

The archived [earlier 380 prefixes](../../../ogi-phylo-results/atg-flow.32u9r9gL/panel/) contributed all 25,080 unordered comparisons. The following averages use the generator weights within each pair. The rows overlap. The probabilities describe the stated models and do not estimate prediction accuracy on a new sample.

| Before arrival | Pairs | Lower | Shared race | Sticky race | Upper | Free race | Graft race |
|---|---:|---:|---:|---:|---:|---:|---:|
| All | 25,080 | 26.18% | 30.97% | 28.50% | 50.33% | 33.65% | 28.29% |
| Equal price | 17,344 | 2.38% | 7.99% | 3.10% | 33.73% | 7.34% | 8.63% |
| Identical optimal sets | 14,527 | 1.27% | 1.80% | 1.37% | 24.01% | 0.0135% | 3.60% |
| Same unique optimum | 12,005 | 1.18% | 1.75% | 1.26% | 12.05% | 0.0077% | 3.49% |

The relative effect of grafting reverses when conditioning on equal current optima. An arrival at a fresh label adds the same product to both arms, which can resolve earlier differences. A graft can expose package-specific rights. This suggests checking the exact affected masks before pricing a larger collection of possible arrivals. A forecast about agreement grants no permission to reuse a proof, bill or search decision.

The prefix sweep and consistency checks took 15.1 CPU seconds on one core. The additional product enumerations are an independent verification pass.

```sh
export OPENBLAS_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
FLOW=../ogi-phylo-results/atg-flow.32u9r9gL
OUT=../ogi-phylo-results/atg-diverge.J37CS3H5/donor
T=docs/atg/diverge_donor_test.py
"$P" -B "$T" -v
"$P" -B "$T" "$FLOW" | diff -u "$OUT/coverage.json" -
"$P" -B "$T" --gate "$FLOW" | diff -u "$OUT/gate.json" -
```
