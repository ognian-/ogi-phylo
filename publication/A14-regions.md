# A14 · Regional grammars and replacement proofs

[Native core](../src/topology_family_regions.cpp) · [Literal tests](../tests/topology_family/a14_regions.cpp) · [Independent replay](../tests/topology_family/a14_regions.py) · [d2 pilot](strassen-d2.md) · [d6 pilot](strassen-d6.md)

Both experiments now separate the **named interior grammar** from the **questions asked on its outgoing edge**. The first object answers how many legal shapes have each response. The second determines which shapes can still tie after attachment. These operations apply to a required clade of 2–16 tips with up to ten children at each interior junction. The containing tree can span several 64-bit words.

## What must survive reuse

The cache lives on one immutable basis of named tips, sparse observations and fixed reference. An interior address includes the exact cut and both lists of constraints wholly contained in it. A ban crossing the cut is impossible and must never be truncated into a local ban. In the subset recurrence each unordered split has one orientation. Group trees only by the subset, joint Fitch vector and score. This preserves even more expensive responses so the proof can reproduce the original candidate count. The unrestricted local maximum is 29!! = 6,190,283,353,629,375, which fits a 64-bit counter. The enclosing family uses arbitrary-precision integers.

Every grouped state retains **all** its child pairs. The clades present in every tie are the intersection across these pairs of the parent clade together with the compulsory clades in both child states. Intersect again across every retained root class to obtain the regional implications. For single-site [event counting](A14-events.md) pass the histogram of raw Fitch masks obtained after filtering on whole joint profiles.

Each continuation test has its own address. Compute the exterior masks on the current containing hierarchy before lookup. For each variable site, record the allowed masks on the opposite end of the edge. For a profile, subtract the minimum penalty at each site and add it to the price. Each remaining penalty is 0 or 1 and has at least one zero. The maximum possible advantage over a rival in this product of domains is exactly the number of sites where some allowed mask penalizes the rival alone. Exclude only when the price difference strictly exceeds that number.

The palette test allows every individual base observed on the exterior. A saving against any exterior Fitch set needs a private matching base in that set, so this is safe even when the real exterior is ambiguous. The hierarchy test reroots at the cut, retains the reference and relaxes exterior bans. For a binary alphabet, counts of the two singleton states need only reach two. A single copy cannot beat an opposing singleton. Two copies can flank the entire opposing group. Grouping by letter realizes the tie. For larger alphabets the domain includes every nonempty subset of the observed palette.

A d2 box can import a common exclusion only at the identical named cut, with the same raw profile and price, and if its exterior domains are subsets of the common ones. The strictly cheaper replacement may be outside the receiving box. It proves failure of unrestricted optimum membership. This argument cannot raise the receiving box's score floor.

## Replay artifacts

| Table | Contents |
|---|---|
| `regional-inputs.tsv` | Every request, including cache hits. A repeated premise cites its first consecutive occurrence. Masks use the full named order. |
| `regional-rules.tsv` | All nodes of each interior chart. Local mask bits follow increasing global tip rank within the cut. Each split references two earlier nodes. |
| `regional.tsv` | Every root response at each distinct context, with its grammar node, score, multiplicity, decision and, for strict exclusions, the rival row and guaranteed positive gap. |

All identifiers in these artifacts start at one. Zero marks an absent reference. In the arbitrary-parent diagnostic only, `covered` indicates that different rivals win for different parent choices. The two regional bounds use single strict witnesses.

| Experiment | Requests | Interior charts | Distinct contexts | Grammar states | Binary productions |
|---|---:|---:|---:|---:|---:|
| d2, 101 boxes with the two omission probes and closure | 2,053 | 22 | 156 | 48,411 | 1,461,317 |
| d6, palette | 1,981 | 28 | 28 | 317,704 | 3,590,120 |
| d6, rerooted | 1,981 | 28 | 145 | 317,704 | 3,590,120 |

D6 needs 117 more context evaluations when conditioning on the exterior hierarchy. The number of interior charts stays fixed. The resulting stronger exclusions can change the outgoing histograms, so all subsequent event calculations must run again.

## Independent checks

The small C++ test enumerates every binary tree on five named tips. It computes the inside response by Sankoff, tries every allowed exterior assignment and checks all counts, gap witnesses, representatives, common clades and histograms. It exercises crossing bans, a changed exterior attachment, wide masks and a work stop.

The Python audit replays every production, reconstructs the full raw profiles from the named observations and compares the grammar size to an independent inclusion–exclusion count. It rejects duplicate states, swapped duplicate splits, missing ties, stale reuse, and non-strict replacements. It also checks that the requests account for the original A13 panel and subsequent reported probes. On d6 it recounts each contracted skeleton and its filtered refinements. Adding `--events` also lifts the retained root histograms through the skeleton to check the reported site and placement counts. Run alongside the analysis of the enclosing box counts and prices. From the repository root with output directories supplied as shell variables, use

```bash
data=../ogi-phylo-results
prior="$data/larch3-A13-B13.Qmik1IPg/run"
check=(python3 -B tests/topology_family/a14_regions.py "$data/larch3-r21.e5SIe8JE")
"${check[@]}" "$prior/plan-d2" "$blocks" --case d2
"${check[@]}" "$prior/all/plan-d6" "$palette" --case d6 --events
"${check[@]}" "$prior/all/plan-d6" "$rerooted" --case d6 --reroot --events
```
