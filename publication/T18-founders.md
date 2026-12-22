# T18 · Remembering named edits on ordinary d10 search paths

[Seed assignment](../tests/topology_family/t18_founder_seeds.txt) · [Frozen forecast protocol](../tests/topology_family/t18_founder_protocol.txt) · [Forecast receipt](A18-B18/t18-founder-lock.sha256) · [Independent follow-up](../tests/topology_family/t18_founder_replication.txt) · [Research archive](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/founder/) · [Replay](../tests/topology_family/t18_founders.sh)

**On twelve fresh validation starts, an ordered sweep of remembered edits reduced the remaining native TBR scans from 352 to 38 while matching all twelve terminal scores.** The sweep also paid for 896 address evaluations and 16,311 binary joins. A shuffled sweep needed 48 scans, but on 34310 it improved the final score from 631 to 629. The scan comparison measures residual native search. It excludes training, proposal processing, Python execution and initial single-founder optimization.

The first recalled move alone captured the full first-scan price improvement on all 30 discovery lineages and all 12 later validation lineages. This result is highly specific. Each time it moved exactly the same six tips, KY658056 through KY658061, above LC174234 in the same alignment. The d10 unrestricted score interval remains **628–629**.

## What was held out

Use the [T17](T17-founders.md) de novo cohorts 33101–33118 and 33201–33218 to construct the dictionary. Acquire [30 new de novo starts and 12 warm controls](A18-B18/t18-founder-acquisition.tsv), retaining every lineage. Seeds 34101–34130 break ties in exact UPGMA on the original d10 tip distances. Seeds 34131–34142 independently refine the R21 warm witness. All use the T17 pinned single-founder tool followed by full native TBR to the first flat scan. The de novo single-founder phase paid 677,104,989 work and 102,415,777 audit units.

Give the [forecaster](../tests/topology_family/t18_founder_predict.py) only direct endpoint clades, their tree hashes and the lineage keys. These endpoints are all distinct from each other and the historical direct inputs. Exclude current prices and future scans. Freeze the [active lists and triggers](A18-B18/t18-founder-reservations.tsv), priorities and scrambled destinations before grading. The trajectories already existed on disk when forecast. This tests algorithmic transfer on new trajectories from the same acquisition process and alignment. The later 34301–34312 replication freezes the scheduling code before acquiring the new starts.

## A transferable address

For each strict historical TBR change, infer an ordered triple $(M,D,X)$ from the two named trees.

- Detach the named span $M$. Suppress its old parent. Attach above span $D$ in the remaining tree. A destination that appears only on suppression is legal if its union with $M$ was present initially.
- If $X$ is supplied, place the root of the moved component on edge $X$ versus $M \setminus X$. Either side can name that original unrooted edge. When only a root change is required, leave the exterior unchanged.
- Choose one canonical description among the candidates that reproduce the exact named endpoint. Reject missing spans, no-ops and incompatible joins. A move can become feasible again after other edits. Recompute legal addresses with the new tree.

[Historical reconstruction](../tests/topology_family/t18_founder_addresses.py) recovers all 1,025 strict moves as **101 distinct addresses**. The [dictionary](A18-B18/t18-founder-dictionary.tsv) contains no node IDs or genome constraints. For each fresh direct tree the topology-only filter admits 40–50 addresses on de novo starts and 17–30 on warm controls.

## Frozen predictions

[Matched budgets](A18-B18/t18-founder-policies.tsv) · [Per-start comparisons](A18-B18/t18-founder-direct.tsv) · [Availability along the native paths](A18-B18/t18-founder-coverage.tsv)

Rank by total historical gain, by gain conditional on direct legality with one extra denominator count, by gain in the six closest historical direct trees, by agreement of sister and split masks, or by gain in the first five historical scans. The ridge comparator applies the spectral filter $K(K+32I)^{-1}$ on the training cohort. $K$ counts shared named clades. For a held start replace the left factor with the vector of shared counts against training trees. The response columns are cumulative historical gains by address. Score ties use historical gain then the named address. Controls permute the eligible list or rewire targets, preserving the moved span and matching target size as closely as possible.

| Strategy on 30 de novo direct endpoints | Gain from one probe each | Exact native first action | Gain from five probes each | Native selections from the first five scans covered by those five |
|---|---:|---:|---:|---:|
| Historical gain | 60 | 26 | 60 | 89 / 150 |
| Conditional gain | 60 | 26 | 60 | 106 / 150 |
| Six neighbors | 60 | 25 | 60 | 102 / 150 |
| Local split agreement | 60 | 26 | 60 | 58 / 150 |
| First-five historical gain | 60 | 26 | 60 | 119 / 150 |
| Shared-clade ridge | 60 | 14 | 60 | 101 / 150 |
| Shuffled order | 16 | 0 | 39 | 15 / 150 |
| Rewired target | 1 | 0 | 1 | 0 / 150 |

The first historical-gain address required 477 joins and 30 reference prices over 30 starts. It achieved two points each time. It was always chosen within the first five native scans. Exhausting 590 NNIs per start paid 17,700 probes and gained a total of 16. The expense of creating rankings is separate. The [work receipt](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/founder/predict-work.tsv) includes 936,134 control-construction tests. The 150- and 600-unit comparisons in the budget table use retrospectively truncated prefixes charging one unit per actual join and reference price. These budgets exclude address construction and scoring arithmetic. A deployment needs a cost estimate before buying the next probe.

Among 1,373 legal remembered actions at the de novo direct roots, 855 improved immediately. Only two of 1,373 rewired counterparts did so. Of 696 remembered actions both initially active and later chosen by native TBR, **33 had no immediate gain**. Another 168 of the 885 native improvements had a familiar address that was initially absent. The remaining 21 were absent from the dictionary. On the 12 warm controls, 246 remembered moves were neutral and 24 cost one point. None improved. The [named address tests](A18-B18/t18-founder-legacy.tsv) are particularly informative.

- The T17 two-ended XY trigger fired 14 times and predicted all 14 native adoptions, without false positives. At each direct endpoint X alone was neutral, Y saved one, both orders saved two and the native move occurred by step 4, counting from zero.
- The 68-tip move from 33211 was legal on eight fresh direct trees. Six were neutral, one saved one and one saved two. No native trajectory selected it. Two new two-ended moves also escaped the historical catalogue.
- In the [five-tip ABC tests](A18-B18/t18-founder-abc.tsv), A and C were unavailable at all 927 observed starting points of native scans. At all direct and terminal endpoints B cost three, then C recovered the three points. No fixed sequence improved. The positive T17 intervention identifies a mechanism with no measured prevalence here.

## From rankings to a search policy

The exploratory [walks](A18-B18/t18-founder-walks.tsv) use the same 101 names. Accept a change only after verifying a strict decrease. Update the actual tree immediately, rescan legality and repeat passes until a complete pass yields nothing. A formerly absent move may enter well after the first pass starts. For the best-immediate rule reprice all current offers and choose only the best on each pass.

The [summary](A18-B18/t18-founder-summary.tsv) covers 30 de novo lineages. They needed 990 points of gain in aggregate to match the original terminal scores. Chronological order sorts by median step of use in the T17 trajectories, ties by descending total historical gain then address. The frozen menu keeps only actions originally available, respecting current legality. Shuffle and reverse use the identical acceptance rule with different fixed orders.

| Sweep | Points saved before native continuation | Originally hidden moves accepted | Price probes | Remaining native scans |
|---|---:|---:|---:|---:|
| Direct, re-encoded only | 0 | 0 | 0 | 915 |
| Frozen menu, historical gain | 767 | 0 | 1,551 | — |
| Reopened menu, historical gain | 900 | 140 | 2,676 | — |
| Repeated best immediate | 910 | 139 | 28,760 | 104 |
| Reopened, shuffled | 911 | 132 | 2,803 | 101 |
| Reopened, reverse chronological | 871 | 137 | 2,818 | 135 |
| Reopened, chronological | **946** | 131 | **2,363** | **68** |

The initial sort uses only the historical corpus. This software recomputes topology maps after accepted moves. It does not charge those updates as Fitch joins. For chronological replay there were 6,161 legality tests and 43,292 binary joins. The 131 originally hidden moves contributed 132 points. For native continuation alone, the original 1,024,501,434 units fell to 76,237,114. Dashes denote sweeps without native continuation. Every completed continuation includes the flat scan.

[Re-encoding controls](A18-B18/t18-founder-control-resume.tsv) held all 30 scores and the scan count fixed. [Chronological replay](A18-B18/t18-founder-resume.tsv) matched 29 terminal scores and improved 34116 from 630 to 629. Shuffled and reverse order also found that improvement. The compelling distinction is how much repair each order left to native TBR. No search times or interchangeable work units are inferred from the scan comparison.

### Frozen replication

Select the chronological rule after the exploratory comparison, then [lock its code and predictions](A18-B18/t18-founder-validation.sha256) for 12 additional de novo seeds. The [replication protocol](../tests/topology_family/t18_founder_replication.txt) predates acquisition. The first proposed move again matched the native first price 12/12. The XY rule predicted four adoptions, all four occurred, and none occurred among the remaining eight lineages.

| Native continuation | Scans | Native work | Additional address probes | Additional joins | Final score comparison |
|---|---:|---:|---:|---:|---|
| Original | 352 | 394,953,367 | 0 | 0 | Reference |
| Chronological | 38 | 42,135,016 | 896 | 16,311 | 12 ties |
| Shuffled | 48 | 52,991,682 | 1,006 | 20,016 | 11 ties, one two-point win |

The [per-lineage data](A18-B18/t18-founder-replication.tsv) meet both specified scan targets. The exceptional shuffled result on 34310 suggests retaining alternative orders when spending search work on a plateau. It does not show that the shuffled order is more reliable. This replication and the main panel use one alignment and one acquisition process.

## Which dormant actions are worth checking?

Use a [directed graph](A18-B18/t18-founder-links.tsv) with the 101 addresses as vertices. For a strict historical move $u$, add a unit to $u \to v$ if $v$ was never legal before this move, first became legal immediately afterward and was adopted at some later step. The edge can span many steps before use. In the 30 new de novo traces, 159 of 168 first activations that eventually paid off took more than one step from opening move to use. The median lag was seven strict moves, with a maximum of 28. For example, 48 opened 57 on 36 training paths and 29 new paths. Those 29 activations led to use two to five steps later.

This is an exploratory test on the untouched native paths after grading the main forecasts. Given an observed move and the set of addresses available at least once so far, [predict](../tests/topology_family/t18_founder_links.py) which dormant addresses deserve a legality check. The forecast does not see the changed tree. Grade whether each offer first became legal at this step, then whether native TBR later chose it. Give timing, popularity and seeded shuffle the same number of offers at the same steps. Use the same historical labels for the two learned controls.

| Minimum training support | Offers | First became legal | Later used | Timing only, later used | Popularity only | Shuffled |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 421 | 290 | 165 / 168 | 105 | 47 | 5 |
| 4 | 207 | 157 | 135 / 168 | 96 | 40 | 3 |
| 12 | 108 | 76 | 76 / 168 | 56 | 40 | 2 |

The three misses at support one all followed previously unseen moves. [This comparison](A18-B18/t18-founder-activation.tsv) covers 885 updates. It conditions on observing the preceding move. It cannot predict which move the native oracle will choose, and it has yet to be tested on a path changed by its own decisions. The graph suggests an efficient work queue for reopening dormant addresses after a known edit. Periodic complete passes would retain coverage of unfamiliar transitions.

## Neutral edits on the native plateau

Use the 42 original native terminals, including 14 at 629. Extend the dictionary from 101 to 109 by adding prior named experiments and the individual ends of joint moves. The [terminal search](A18-B18/t18-founder-terminal.tsv) priced 1,022 legal named first moves. Allowing at most one point of intermediate loss admitted 980. Probe all remaining legal addresses anew after each, including 285 previously unavailable choices. **None of 23,172 second probes improved its original terminal.** Of those, 17,223 tied the terminal. The 14 best terminals contributed 7,665 second probes. The full panel used 24,194 address probes and 585,236 joins.

Take up to two neutral and two one-point uphill distinct prefixes per terminal at random. Match the budget by receiver and initial price with NNIs outside the remembered endpoints. Finding these controls used 24,780 NNI probes and 409,226 joins. Give both sides [one full native TBR scan](A18-B18/t18-founder-second.tsv) from the new endpoint. The 324 scans cost 364,921 native work units. Each of the 78 uphill samples in each group recovered its original price. All 84 neutral NNIs tied. **Eight of 84 neutral remembered prefixes enabled a strict one-point gain** in eight different lineages. Two reached 629. The remaining 76 tied.

This distinction has a concrete explanation. The same 101 training addresses can reconstruct every historical strict transition, and two additional second moves were missing even from the extended 109. Reconstruct the eight successful second steps from their native witnesses. Seven use one new move and one uses a second new move. The [three ordered pairs](A18-B18/t18-founder-motifs.tsv) use five distinct moves in total.

- In pairs 0 and 1, reattach KP170837 to one of two named destinations. Move LC174250 to the same five-tip span in either case.
- In pair 2, relocate an eight-tip span above a 167-tip destination and place KX655516 above KJ751657 and KJ752683.

### Transfer the two new addresses

Test these three pairs in both orders at every original terminal and at all twelve original TBR terminals from 34301–34312. This is exploratory validation. The twelve scores were known, but their moves had never been probed for discovery. [Paired replay](A18-B18/t18-founder-escape.tsv) improved 24 of 42 discovery terminals, all from the 30 de novo lineages. **Six of twelve held terminals improved by one in 57 probes and 594 joins.** The 34302 and 34303 terminals reached 629. Both orders worked in every successful case. Each individual change was legal and neutral. The gain comes from using the pair together, and requiring the first move to open a previously absent address would miss it.

Test the specificity of the pairings by enumerating every legal two-step sequence with distinct moves from these five, starting at each terminal. The [pair ledger](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/founder/compound-pairs.tsv) includes 96 legal orders of the recovered pairs on the discovery terminals and 20 on the held terminals. All 116 improved by one. The other 256 legal orders on discovery and 63 on validation all tied. These rows share moves, terminals and an alignment. They are dependent observations.

[Enumerating all orders using each move at most once](A18-B18/t18-founder-compound.tsv) also yielded a two-point saving on six discovery lineages and on 34309, where a four-move sequence took 632 to 630. The full search on validation used 438 legality tests, 266 probes and 3,117 joins. The [menu indices](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/founder/compound-menu.tsv) index this five-move search separately from the training dictionary. These outcomes justify caching paired effects even when both individual changes are currently legal. The next comparison should freeze this dictionary before collecting fresh starts, combine it with the chronological sweep and charge for discovering new partners.

### A finite split grammar

Independently of the new second addresses, collect literal splits from all 42 native terminals, then add all admitted first endpoints and finally the nonworsening paired endpoints of the original 109-address search. Reprice the combined grammar bottom up, retaining the ties in every optimal profile, reconstructing an example and checking the [exact named topology counts](A18-B18/t18-founder-pool.tsv).

| Split sources | Splits | Best score | Distinct best topologies, rounded |
|---|---:|---:|---:|
| Original native terminals | 2,570 | 629 | $1.31834 \times 10^{54}$ |
| Add one move | 2,928 | 629 | $3.40154 \times 10^{56}$ |
| Add second moves | 2,937 | 629 | $5.77726 \times 10^{56}$ |

The counts are for this restricted grammar on d10. The roughly 438-fold increase compares nested panels here. Neither this calculation nor the terminal searches settle the existence of a score-628 topology.

## Replay

The research driver uses Python's standard library, the earlier research scripts and the archived inputs and native executables used by T17. Run it from this checkout with the sibling results directory available. The final parameter limits acquisition concurrency to one or two workers. Full acquisition requires a fresh work directory.

```bash
bash tests/topology_family/t18_founders.sh --check \
    ../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/founder
d=$(mktemp -d)
bash tests/topology_family/t18_founders.sh ../ogi-phylo-results "$d/run" "$d/report" 1
for report in "$d"/report/t18-founder*
do
    cmp "$report" "publication/A18-B18/${report##*/}" || exit 1
done
```

The [archive checksums](A18-B18/t18-founder.sha256) cover 45 records including the two forecast receipts and a manifest of 4,659 binary tree files. The check command verifies those files without new acquisition. All stages ran separately in the archived experiment. The wrapper was syntax checked and its verification mode passed. A second full acquisition was not run.
