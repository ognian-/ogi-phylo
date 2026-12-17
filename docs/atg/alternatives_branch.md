# Exact replacements on d10

**The verified interval remains 625–629.** An integer assignment of cost 625 is a witness about a relaxation. It shows why that bank cannot certify 626. Its site coordinates need not come from a legal tree. The independent proof control below reconstructs the earlier 625 floor. The incumbent tree and ownership of the historical record stay unchanged.

## The entire incidence family reduces to two rectangles

For the fixed d10 structural partition, the answer to the shared-occurrence question is exact. The 667 site columns have 774 auxiliary occurrence columns in 189 blocks. The score is 375 plus the site sum. Write $C_i$ for the sum of excesses on sites of block $i$ minus its structural debit. Each bridge requires $C_i$ to cover the sum of its nonnegative occurrence variables. The [incidence inequality](incidence.md) charges a set of such variables the one-hot nullity of any selected set of distinct observed tuples on any common selection of blocks. Include the reference as an observation.

Use zero-based indices in the 1,441-column bank. Let $A=\{685,788\}$, $B=\{806,840\}$ and $D=\{899,910\}$ in blocks 0, 1 and 2. Both $A\times D$ and $B\times D$ are observed rectangles. Their incidence inequalities require at least one unit on each of $A\cup D$ and $B\cup D$.

**These two rows imply every such incidence inequality, at any arity and over any field.** The short [certificate and replay](alternatives_branch_chordal.py) use the observed tuples from the actual source and the prior's structural partition. The argument has three steps.

1. Make one vertex per label, colored by its block, and join labels appearing in the same observation. Check an elimination order by filling the remaining neighbors of every deleted vertex to a clique. Forbid same-color edges. If the check succeeds, every selected set of distinct observed tuples on a common block set has independent one-hot columns. Indeed, the earliest label in those tuples can belong to only one tuple. All other labels in a tuple with that label must be later neighbors, with at most one available per block. Its row is a pivot in every field. Remove that tuple and repeat.
2. Label 910 occurs at observation indices 25 and 288. Give the first occurrence its own label. The refined graph admits such an order without any fill. Lift any set of distinct original tuples by choosing one observation per tuple. The lifted columns are independent and merging the label back loses at most one rank. Thus every nullity is at most one.
3. Recheck the original graph deleting the singleton 899, then 910, then each pair in $A\times B$ separately. Valid orders require 0, 0, 0, 1, 1, 0 fill edges respectively. A dependent support must meet every deletion set, so contains both labels of $D$ and either all of $A$ or all of $B$. Each nonzero charge is therefore dominated by one of the two rectangles.

The greedy search uses bitsets. A separate set-based replay validates all seven complete orders, the source and prior hashes, both rectangles, the split premise and all fills. Failure to find an order by this heuristic would be inconclusive. The graph argument concerns this partition and its one-hot incidence family only.

### Project and lift

Consequently site feasibility for all bridges and all such incidence rows is exactly

$$
 C_i\ge0\quad (\text{all }i),\qquad C_0+C_2\ge1,\qquad C_1+C_2\ge1.
$$

Put $t=\min(1,C_2)$ on label 910 and $1-t$ on each of 685 and 806, with all other labels zero. This lift preserves integrality. No further inequality of this incidence family, or valid rounded combination of the bank rows, can remove an integer site vector with a feasible lift.

[Projection](alternatives_branch.py) retains pure site cuts and weakens mixed rounded rows to tautologies. That may weaken the fractional relaxation. Each site solution is lifted and checked by integer substitution against every original row, including the 810 rows with positive occurrence coefficients. The projected LP is only used for search. Each leaf in an exclusion proof expands its two artificial prices into the original bridge and incidence rows 485 + 487 + 674 and 486 + 487 + 675. The omitted occurrence coefficients sum to nonpositive values. The code recombines repeated row masses with integers and checks each box on the original bank before writing a standard version 6 proof. The public verifier receives no certificate-specific trust or new row type.

## Replacement controls

The pair0 panel contains the two prior 625 assignments and local replacements, 16 distinct site vectors in all. A separate search without the nearest-seed preference found a 17th in 38 fitted nodes. The new portal projection removed all 17, yet the complete portal bank admitted another 625 solution in 92 fitted nodes. The latch branch found one in 18. Signal eliminated these last two. The next comparison uses the same branch budgets, search seed and nearest-child rule within each pair. The projected start removes mixed rows, sorts retained IDs and adds the two sums. These differences affect the path, so the numbers describe the full search procedure.

| Bank and target | Full nodes | Projected nodes | Full simplex pivots | Projected pivots | Exact result |
|---|---:|---:|---:|---:|---|
| U6, exclude 624 | 99 | 86 | 98,028 | 87,330 | Both verified 625 |
| Signal, seek 625 | 17 | 17 | 18,950 | 15,950 | Both found a replacement |
| Joint, seek 625 | 23 | 18 | 21,355 | 18,850 | Both found a replacement |

For U6 the full control is the [previously replayed bounded run](preserve_branch.md). Projection needed 63 leaves compared with 79. Its receipt uses 749 rows, and independent Python and native checks agree on 625. Native work was 1,923,344,441 versus 1,919,637,768 previously. Smaller trees need not make verification cheaper. The fixture is in `branch/pu6`, proof SHA-256 `5d1020aebfb771f7e18813c10d683db6d0c2cf4a22338dc952f48b2b5959590f`.

On the 790,160-row wide bank, enumerate zero, one and two simultaneous site transfers from Signal's full solution and the four separately discovered live solutions. Each transfer removes and reassigns one unit. The [existing exhaustive enumerator](preserve_cover.cpp) allows repeated sites and branches on positive coefficients of a remaining violated row. None of the 15 searches hit its 128-output cap. Their union has **195 distinct site vectors** of cost 625. The count excludes relabelings of the auxiliary coordinates. All also pass with the corresponding origin's auxiliary values fixed. Every one has $C_2\ge1$, explaining why joint occurrence changes bought no extra replacements here. The full uncached reconstruction repeats the exploratory enumeration.

| System | Rows | Survivors of those 195 |
|---|---:|---:|
| Wide | 790,160 | 195 |
| Focus5 | 793,888 | 124 |
| Chase3 | 808,248 | 94 |
| Joint | 810,780 | 72 |
| Complete | 819,811 | 57 |
| Final | 821,415 | 57 |

The final bank also accepts the standalone projected Signal, full Joint, projected Joint and projected Complete assignments. This yields **61 site-distinct witnesses** at 625, with identical sets of full coordinates in two independent grading runs. The Complete search found its assignment in 14 fitted nodes. Starting from that vector, the final search recovered projected Signal in 18 nodes and 19,788 pivots. It counts only once. All 16 historical pair0 witnesses and the 17th separately discovered assignment fail on Final. The archive's `branch/pfinal.points` has SHA-256 `98732b2fc28a65863ec135bc019618260216b7f5d1b00e9e12cd0b406629fe7e`. Together with the verified 625 bound on Final, this determines the finite integer relaxation exactly.

The [panel selector](alternatives_branch_panel.py) separately includes the projected Signal and Focus5 challengers for Chase3 and Joint. It retains up to 64 by farthest-first site distance. Every retained pool covers all its surviving candidates within one transfer. These panels were sent back into subsequent proposal generation. Later survival numbers measure resistance to that adaptive search. They are unsuitable as estimates of performance on an unseen dataset.

A stronger representation would need constraints beyond this one-hot family. A concrete experiment is to choose a second partition where the surviving site vectors have low bridge slack, seek several independent rectangles away from block 2, and tie both partitions to the same site columns. Each must use its own occurrence variables. Adding their site charges without proving a disjoint load would double count. Grade a proposed partition by the cost of the next surviving assignment, even if its raw violation count is large.

## Reproduction

Use the experiment archives as inputs and a fresh output directory one level below the alternatives experiment. The script paths below assume the repository root. The full replacement run takes the shared historical source through the original bank and the indicated dated snapshots. No cache is required.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
T=$A/atg-preserve.NpNf9xFy
K=$A/atg-alternatives.IorJGfXi
I=$A/atg-shift.vh99z6DD/records/d10/inputs
O=$K/reproduce-branch
G=$K/growth
B=$T/release/install/bin/larch3
P=docs/atg/alternatives_branch.py
S=docs/atg/preserve_branch.py
mkdir -p "$O"
python -B -m unittest discover -s docs/atg -p 'alternatives_branch*test*.py'
python -B docs/atg/alternatives_branch_chordal.py "$I" "$O/chordal.json"
python -B docs/atg/alternatives_branch_chordal.py "$I" "$O/chordal.json" --check
python -B "$P" "$O" "$T/growth/u6" pu6 "$T/branch/pilot.point" --target 624 --probes 6 --near --seconds 180 --binary "$B"
python -B docs/atg/preserve_branch_points.py "$T/growth/pair0" "$O/pair0.points" "$T/branch/meta.point" "$T/branch/push0.point" --target 625 --limit 16
python -B "$S" "$O" "$T/growth/pair0" "$T/branch/meta.point" "$B" far0 --target 625 --probes 7 --rounds 4 --seconds 135
for line in 'portal far0' 'latch portal' 'signal latch'; do
    read -r tag seed <<< "$line"
    python -B "$S" "$O" "$G/$tag" "$O/$seed.point" "$B" "$tag" --near --target 625 --probes 7 --seconds 360
done
python -B "$P" "$O" "$G/signal" psignal "$O/latch.point" --near --binary "$B"
python -B "$P" "$O" "$G/focus5" pfocus5 "$O/signal.point" --near --binary "$B"
g++ -std=c++20 -O3 -fPIC -shared docs/atg/preserve_cover.cpp -o "$O/fast.so"
python -B "$P" "$O" "$G/wide" net "$O/signal.point" "$K/dual/live.points" --drops 0 1 2 --limit 128
python -B "$P" "$O" "$G/focus5" nfocus "$O"/net*.points
python -B "$P" "$O" "$G/chase3" nchase "$O"/net*.points "$O"/{psignal,pfocus5}.point
python -B "$P" "$O" "$G/joint" pjoint "$O"/{psignal,pfocus5}.point "$O"/net*.points --near --binary "$B"
python -B "$S" "$O" "$G/joint" "$O/psignal.point" "$B" joint --target 625 --probes 7 --near
python -B "$P" "$O" "$G/complete" pcomplete "$O"/{pjoint,joint,pfocus5,psignal,signal,portal,latch,far0}.point "$O/pair0.points" "$O"/net*.points --near --binary "$B"
python -B "$P" "$O" "$G/final" pfinal "$O"/{pcomplete,pjoint,joint,pfocus5,psignal,signal,portal,latch,far0}.point "$O/pair0.points" "$O"/net*.points --near --binary "$B"
for grade in nfocus nchase pjoint; do
    python -B docs/atg/alternatives_branch_panel.py "$O/$grade.grade"
done
python -B docs/atg/alternatives_branch_panel.py "$O/pfinal.grade" --verify "$G/final"
cmp "$O/psignal.point" "$O/pfinal.point"
sha256sum "$O/pfinal.points"
```
