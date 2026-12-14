# Four new contacts bring Startmat to 59,412

[Chart](paired_clades.py) · [Restricted replay](paired_contacts.py) · [Host donors](optimizer-host.md) · [Witnesses and receipts](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/)

**Exchange a complete rooted subtree with the same set of named leaves.** The stored union of three inputs costs 59,416, as does allowing different internal labels at an identical child partition. Reopening all matching named clades gives 59,412 including UA 1. Independent native assignment and validation and a reread of the reference and all 33,039 named states passed. This is a new candidate tree from a larger language. Only a separate checked submission can add it to a live Source. It supplies a global upper bound. The numerical minima below apply only to their specified finite families.

## What was opened

Each child slot of a production has a fixed set of descendant names. A replacement must have exactly this cover. The chart chooses one production at a time, retaining its complete partition of the names into disjoint nonempty slots. The sizes decrease strictly. By induction the result is a tree with each observed name exactly once. There is no mixing of different layouts between sites.

Three nested experiments use the same sparse whole-profile recurrence.

* **Stored** pools alternatives only for nodes sharing the exact partition and internal assignment, as in the [native merge](label-audit.md).
* **Partition** pools at identical named partitions across assignments. Adjacent parent and child partitions must have occurred together on an input edge.
* **Clade** retains the parent's partition and allows each child to use any input partition on the required names. This is a candidate generator. Treating the new edges as if already present in native merge would invalidate the comparison.

A **contact** counts one internal parent–child partition adjacency absent from all input edges, ignoring stored assignments. A donor DAG supplies its possible edges. No claim is made about their occurrence in historical trees. The idea inspired by the common-index calculations is to retain the entire shared boundary, then explicitly price opening a missing entry. This particular construction is also a direct application of ordinary tree dynamic programming.

## Which donors mattered?

* **F** is the 59,416 four-release [path composite](optimizer-host.md), archived as `host/record-far/verify/witness.pb`.
* **H** is the historical 59,420 [Hamming graft union](../../../ogi-phylo-results/startmat-hamming-one.js9vnYuf/REPORT.md), a DAG.
* **B** is the 59,434 [portfolio](optimizer-host.md) on the older 59,442 founder, archived as `donors/both-combined/witness.pb`.

| Inputs | Best input | Named-clade minimum |
|---|---:|---:|
| F | 59,416 | 59,416 |
| H | 59,420 | 59,416 |
| B | 59,434 | 59,434 |
| F + H | 59,416 | 59,414 |
| F + B | 59,416 | 59,414 |
| H + B | 59,420 | 59,413 |
| F + H + B | 59,416 | **59,412** |

F and B are single trees with no alternatives. Removing any one input from the triple worsens the best achievable score. Although B scores 18 above F, it contributes two further units to F + H. Ranking donors by their individual scores risks dropping precisely such an input. These choices were exploratory. The table measures complementarity, without a claim about acquisition performance or equal generating cost.

### What is the price of an unseen adjacency?

For a legal tree let $C$ be its total and $k$ the count of new contacts. With a nonnegative rational price $p/q$, the chart minimizes $(qC + pk,k)$ lexicographically. For $n$ leaves multiply all pattern weights by $(n+1)q$ and charge $(n+1)p+1$ per contact. Since $k<n$, the two coordinates can be read back exactly. All totals include the fixed reference edge once.

| Price | TOTAL | New contacts | Minimum of TOTAL + price × contacts |
|---:|---:|---:|---:|
| 0 | 59,412 | 4 | 59,412 |
| 1/2 | 59,412 | 4 | 59,414 |
| 1 | 59,416 | 0 | 59,416 |

Thus every derivation of this **three-input closure** satisfies $C+k\ge 59{,}416$. Four contacts are necessary and sufficient for the optimum. The zero-price witness uses parent and child cover sizes (31, 24), (124, 99), (209, 201) and (1,964, 292). The [replay](paired_contacts.py) identifies them by exact named partitions and restores only the selected adjacencies to the partition control. The sizes are descriptive.

### Three changes with no individual or pair gain

Assign bits 1, 2, 4 and 8 to the four contacts above in that order. Each subset enables those contacts without requiring use. Reoptimize all other choices in the partition chart. The two columns below give gains relative to 59,416, from [even](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/even.log) and [odd](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/odd.log) masks.

| Other enabled contacts | Without 4 | With 4 |
|---|---:|---:|
| None | 0 | 1 |
| 1 | 0 | 2 |
| 2 | 0 | 2 |
| 8 | 0 | 2 |
| 1 and 2 | 0 | 3 |
| 1 and 8 | 0 | 3 |
| 2 and 8 | 0 | 3 |
| 1, 2 and 8 | 1 | 4 |

With contact 4 enabled, the lower bound is attained at every budget from zero through four by the empty set and successive additions starting with 4. Thus the exact best total at budget $b$ in the full closure is $59{,}416-\min(b,4)$. Other optimal contact sets might exist.

With 4 absent, **all three singles and all three pairs are flat, while their triple earns one**. Its third mixed difference is one. An additive quadratic model trained to interpolate the empty, singleton and pair gains has no way to recover this term. This is a useful prospective test for a spectral proposal method. Hide triple outcomes and use compatible partition identities and conditional cost profiles to propose triples. Compare a flattening that preserves the actual pair against marginal overlap, pair gain, and direct enumeration. Include the easier path starting with contact 4. The present four contacts were selected from a winner, so these rows establish a failure mode of pair-only interpolation and supply no unbiased forecast of discovery rates.

## How to avoid enumerating large products

A child message consists of a scalar minimum $c$, a mask $M_i$ per reference-aware pattern and a backpointer to one common layout. At parent states $s_i$ the cost is $c+\sum_i w_i [s_i\notin M_i]$. The following two reductions preserve the minimum for every external assignment, including any contact charge already incurred.

1. Delete an alternative $v$ when another $u$ in the same slot satisfies
   $c_u+\sum_{i:M_{vi}\not\subseteq M_{ui}}w_i \le c_v$.
   The sum bounds the maximum possible disadvantage of $u$ in that context. This can discard tied histories. Preserve the underlying donor records for later changes to the language.
2. If a parent site has one base $a$ such that for every rival $b$,
   $\sum_j \min_{M\in P_{ji}}([a\in M]-[b\in M])>0$,
   then $a$ wins the child votes under every simultaneous choice. Here $P_{ji}$ is the set of masks in slot $j$ at site $i$. The parent mask is fixed and its cost separates into child contributions. A strict majority of fixed reference votes suffices as a fast test. Within each slot group alternatives by their remaining masks. Retain the cheapest after charging mismatches to all such forced bases. Recompute the ordinary join from unadjusted costs on those survivors so each mismatch is paid once.

Apply the second test to products above 128. On the full archived replay, 93 such products all collapsed to one choice apiece. The largest had **22,799,473,113,563,136** tuples after the first reduction. Across all nodes only 47,026 products were evaluated, with maximum output width three. The script stops on unresolved products above 50,000 or over a million joins in a chart. No cap intervened in the reported completed rows. A local randomized check compares the incoming cost for every exterior state before and after the reductions on 128 small instances.

## Controls and archive

The [archived controls](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/control.log) reproduce every [d1–d10 endpoint](label-audit.md). All ten remain flat in both enlarged languages. On d4 the maximum internal width rises from four to ten with no gain. This is reason to target diverse donor histories first.

| Archive under `donors/` | Stored | Partition | Clade |
|---|---:|---:|---:|
| `union-baseline` from 59,442 and its 59,441 first pair | 59,441 | 59,441 | 59,441 |
| `union-wide-combined` from 59,442 and five repairs | 59,437 | 59,437 | 59,437 |
| `union-3` from 59,442 and both preceding donors | 59,437 | 59,437 | 59,437 |
| `union-transfer` from 59,418 + B + H | 59,418 | 59,418 | 59,413 |
| `clade-fresh` from 59,418 + 59,432 + 59,435 | 59,418 | 59,418 | 59,416 |
| `clade-all` from the transfer union and additional repairs | 59,416 | 59,416 | **59,412** |

The first four stored controls have native merge and chart receipts in their own directories. The Python stored scores match. The first pair at carrier 9,841 releases 16,809. One of the five wide repairs releases both of those nodes at carrier 4,500, and has the identical changes of +1 at 6,865 and −1 at 27,577 and 27,638. These proposals overlap. The chart resolves their actual combined value. A further control using the transfer union, F, the 59,432 tree, the full original graft union and the same-tree Startmat drift DAG also verified 59,412 (`clade-more`).

The original [59,412 witness](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/clade-all/verify/witness.pb) has SHA-256 `efec32aed43440d26d5fdbb71176f7d5174adeaa331c3d89cb3bfa874bbbda14`. The [three-input four-contact witness](../../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/clade-contacts/verify/witness.pb) has SHA-256 `aaeeabb0f637f92eb794707976c5d524e2b59ccff74d406a1be8e4caa38a7317`. Both have actual UA 1. The files named `candidate.pb` preserve provisional labels before native reassignment. Verify and use the witnesses.

## Reproduction

Run in Bash from the checkout with the trusted sibling archive and an available CPU. The script prints input digests. The Python chart uses only the standard library and local modules. The optional verification invokes a pinned native binary. These readers address the archived concrete single-allele schema. Use the usual validation path for other inputs.

```bash
R=../ogi-phylo-results
D="$R/atg-native.BSPHH5Oj/donors"
F="$D/../host/record-far/verify/witness.pb"
H="$R/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/source.pb"
B="$D/both-combined/witness.pb"
binary="$R/topology-certify.lD1gEaw1/release/larch3"
cpu=8
out=$(mktemp -d)
paired_chart() {
    taskset -c "$cpu" python3 -B docs/atg/paired_clades.py "$@"
}
paired_chart --self-test
paired_chart "$F" "$H" "$B" --clade-only --contact-price 0 \
    --out "$out/contacts" --verify "$binary" --cpu "$cpu"
paired_chart "$F" "$H" "$B" --contact-price 1/2
paired_chart "$F" "$H" "$B" --clade-only --contact-price 1
taskset -c "$cpu" python3 -B docs/atg/paired_contacts.py
paired_chart "$F" "$H" --clade-only
paired_chart "$F" "$B" --clade-only
paired_chart "$H" "$B" --clade-only --contact-price 0
paired_chart "$H" --clade-only
```

The subset script reads the archived four-contact witness. Positional integers restrict the masks to replay. To independently regenerate the larger run and controls, keep the same shell variables.

```bash
paired_chart "$D"/union-transfer/source.pb \
    "$D"/../host/{record-far,record-far-nested,record-low}/verify/witness.pb \
    "$D"/{combined-all,low-combined-all}/witness.pb \
    --out "$out/all" --verify "$binary" --cpu "$cpu"
cmp "$out/all/candidate.pb" "$D/clade-all/candidate.pb"
for case in baseline wide-combined 3 transfer; do
    paired_chart "$D/union-$case/source.pb"
done
paired_chart "$D"/../record-59418/witness.pb "$D"/{combined-all,low-combined-all}/witness.pb
paired_chart "$D"/union-transfer/source.pb "$F" "$D"/combined-all/witness.pb \
    "$R"/startmat-hamming-one.js9vnYuf/full-original-graft-union/source.pb \
    "$R"/same-tree-drift-qualification.lvUGGl18/suite-v2/startmat/larch/run/owner/source-000034.pb \
    --clade-only
for plan in "$R"/same-tree-drift-qualification.lvUGGl18/suite-v2/d{1..10}/larch/cold/PLAN.json; do
    path=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["source"]["path"])' "$plan")
    paired_chart "$R/${path#*/ogi-phylo-results/}"
done
```

The two path composite variants in `clade-all` are byte-identical. Their repetition has no effect on a set of partitions. For the native stored controls, each `union-*/PLAN.json` contains the exact binary, input hashes and argument vector, and `chart.l3` holds the script. Rebase the temporary input paths under `/tmp/larch3-repairs.*/` to `$D/../host/` keeping the suffix beginning with the run name. Use a fresh working directory and pass the new absolute script path. The transfer control used a 360-second watchdog and completed close to that limit under concurrent load. No wall-time comparison is inferred here.
