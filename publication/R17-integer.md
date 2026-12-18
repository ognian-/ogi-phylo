# R17 · Reconstructing the d6 and d7 global certificates

The useful opening depended on the problem. A single longer call closed
d6 at **853**. On d7, two checked continuations gave **4,224** under
the same production cap as one call reaching **4,216**. Further growth
on the d7 checkpoint raised it to **4,245**. Two time-limited attempts
to refit reached no solve. These are certificate
reconstructions on existing literal trees. The historical verified
optima remain 853 and 4,247.

## What changed when the search restarted

The control used the [R16 installed executable](R16.md#build-and-verification)
and exactly the two R16 repeat `witness.pb` files. Each path began with
only that tree. Its upper score, actual UA cost of zero, reference and
observations matched the [release register](benchmark-r16-release.tsv).
Both trees also match the R5 source trees byte for byte. Each
continuation read only its own predecessor. No donor, historical
checkpoint or saved integer assignment entered the experiment.

The automatic starter had 2.4 billion production units. All calls set
`--branch-percent 0`. The two policies shared the same total production
limit per case. The staged policy spent at most 12 billion in its first
call and 26 or 58 billion in its second, giving the last call the
unspent balance. A restart includes reading the earlier proof, restoring
the bank, fitting and saving the next state. Each call also paid for
internal verification and an independent replay with just `source.pb`
and `proof.txt`.

| Case and schedule | Lower bounds | Last packing | Last rows | Production | Internal checks | Replay | Total |
|---|---|---:|---:|---:|---:|---:|---:|
| d6, one call, cap 64 | **853** | 852.07265626 | 50,178 | 44.122 | 0.173 | 0.089 | 44.384 |
| d6, staged, cap 64 | 849 → 852 → 852 | 851.84400665 | 57,094 | 60.919 | 0.444 | 0.272 | 61.635 |
| d7, one call, cap 128 | 4,216 | 4,215.57277876 | 22,335 | 99.818 | 0.692 | 0.353 | 100.863 |
| d7, staged, cap 128 | 4,202 → 4,208 → **4,224** | 4,223.59622911 | 46,165 | 111.686 | 1.734 | 1.046 | 114.467 |

Costs are billions of metered units. The [stage records](R17-integer.tsv)
include both memory peaks, elapsed times, integer bounds and exact
numerators and denominators. Each verifier had a separate 120 billion
total limit. Calls ran on one worker each, with 8 GiB and a shared
2,400-second deadline per opening policy. The paired wall times varied
with concurrent load. Equal caps left different unused balances, so
these comparisons measure reachable bounds under a limit.

On d6 a small change in the final packing moved it above 852 and
therefore sufficed for a global proof. The one-call policy used 18
passes and 39,011 pivots. The staged policy used 31 passes and 47,714
pivots. It added 20,174 rows in its last call while retaining the
previous integer proof. The larger bank did not close the gap.

On d7 the single call completed nine passes. The staged policy made
four, seven and four passes. Its second call started at pass three, the
saved state of the first call. Counts of passes attempted and the
checkpoint cursor can differ. The solver checks that another round
is affordable before starting one. A resumed fit can also change the
active rows and resets the estimate of the next round's cost.
Both effects can alter how much of a fixed limit is useful. This pair
does not identify which caused the gain.

At the original founder the R16 evidence pass returned 31 starter
blocks for d6 and 194 for d7. The 2.4 billion starter on the optimized
trees returned 31 and 2,123. Starter size is available before setting
the main proof allowance. These measurements motivate allowing a
longer opening on small, nearly closed cases while reserving enough
work for continuation on larger ones. Two cases alone cannot establish
a universal block threshold.

## Continuing the d7 reconstruction

After the paired trial, the d7 staged result received additional calls
of up to 120 billion apiece. We fixed a switch to `--probe refit` when
the integer gap reached two or there were two consecutive calls with
no integer gain. The [refit policy](../src/topology_certify_temporal.hpp)
prices guards and requests an extra fit when the packed charge is
within one quarter of the current integer ceiling. The policy name
alone does not imply the fit ran. The ledger reports `refit_work`
and includes all three counters inherited from the staged opening.

| Follow-up | Saved rows | Last packing | Lower | Call production | Cumulative production | Cumulative through replay |
|---|---:|---:|---:|---:|---:|---:|
| Growth 1 | 69,931 | 4,238.87404488 | 4,239 | 104.842 | 216.528 | 220.396 |
| Growth 2 | 93,529 | 4,242.76707580 | 4,243 | 97.210 | 313.738 | 318.717 |
| Growth 3 | 117,617 | 4,243.99999430 | 4,244 | 111.879 | 425.617 | 431.727 |
| Growth 4 | 139,922 | 4,244.80084860 | 4,245 | 85.097 | 510.714 | 517.974 |
| Requested refit, 184 s | — | — | 4,245 | 5.151 | 515.866 | 523.896 |
| Requested refit, 55 s | — | — | 4,245 | 9.145 | 525.011 | 533.812 |

After the third follow-up the gap to the tree was three and the
fractional packing was only 0.00000570 below the current integer
bound. The scheduled switch still required another ordinary call.
The numerical proximity alone certifies no additional point. A fourth
call crossed that threshold and reached 4,245 at pass 36. This is
12.373 billion less production to that integer than the R7 pass-35
history below. The program and controls changed between those runs,
and their saved states differ.

The continuation had a 1,296-second limit with 60 seconds reserved for
replay. At the switch only 184 seconds remained for the next producer.
It spent 4.766 billion units on state handling and returned the checked
proof without a checkpoint. The experimental driver always follows its
immediate predecessor, so the final attempt received just the proof
and tree. Both attempts reported zero solves, zero temporal frames and
zero refit work. Neither tests the effect of refitting the pass-36 bank.
The [fourth growth receipt](../../ogi-phylo-results/larch3-r17.beSc2vA4/integer/d7-next/3/run/)
is the useful restart. A production controller should retain this
state if a short continuation returns the same bound without a bank.
The table charges both attempts, all internal checks and all replays.
The remaining two points are a reconstruction gap on this path.

## Which checks historically closed the gaps

The [historical ledger](R17-integer-history.tsv) reconstructs the
actual budget paths. It checks the source, proof and discovery bytes
for every parent and matches the archived d7 lineage hashes. Its
`cumulative_certify` counts the certificates on a selected path.
`cumulative_with_evidence` also charges the opening solve's preliminary
evidence. The historical counters span several generations of the
program. They exclude optimizer cost, separate replay and the experiments that
selected each schedule. The [history script](benchmark-r17-integer-history.sh)
audits the existing receipts without running those searches again.

The [R5 opening](RECONSTRUCTION.md) on d6 reached 848 with a version 6
proof after 1.732 billion units of branching. Two 96 billion calls,
each limited to 230 seconds, spent 22.805 and 22.042 billion and
reached 851 then 853. The last version 5 proof used a packing of
852.00434824. The route cost 54.695 billion in certificate production,
55.267 billion with initial evidence and another 0.592 billion in
internal checks. The R17 long call closes by fractional packing alone.

On d7, [R5](RECONSTRUCTION.md) reached 4,202, 4,207, 4,226 and 4,229.
[R6](PARTITIONS.md) raised that to 4,231, 4,236, 4,241 and 4,243.
The [R7 control](BANKS.md) then reached 4,245 at pass 35, after
523.088 billion in certificate production. Another growth call
held 4,245 at pass 38 after 619.629 billion. A compact integer search
then found a full surviving point and held 4,245 at 675.319 billion.
All three owned the **same proof hash** with different discovery
states. The final calls below each had a 96 billion cap.

| Parent | Final action | Final lower | Additional production | Cumulative production |
|---|---|---:|---:|---:|
| Pass 35 | [Fractional guards](CHALLENGERS.md) | 4,246 | 64.073 | 587.161 |
| Pass 35 | [Immediate refit](TEMPORAL.md) | **4,247** | 74.513 | **597.601** |
| Pass 35 | [Early integer probe](CHALLENGERS.md) | 4,247 | 79.311 | 602.399 |
| Pass 38 | [Fractional guards](CHALLENGERS.md) | 4,247 | 42.868 | 662.496 |
| Pass 38 | [Early integer probe](CHALLENGERS.md) | 4,247 | 61.077 | 680.706 |
| Full surviving point | [Guards](ADAPTIVE.md) | 4,247 | 70.370 | 745.689 |

The pass-35 refit spent 4.626 billion on an extra fit and finished with
4,246.34338153, enough to prove 4,247. Its complete selected path cost
598.201 billion with preliminary evidence plus 6.849 billion in internal
checks. Ranking the final calls alone would have preferred the later
pass-38 guard run and missed the cost of reaching that state.

## Reproduction

The [trial archive](../../ogi-phylo-results/larch3-r17.beSc2vA4/integer/)
retains each independent replay, stage command and checksum manifest.
Run from the research checkout with a new output directory. Set
`A` to the directory holding the named result archives. Elapsed time
and the final continuation deadline depend on the host. The old
opening commands and bytes stay in their original archives.

~~~bash
set -euo pipefail
A=$HOME/github/ogi-phylo-results
T=$A/larch3-r16.ukqoVen2
L=$T/final/install/bin/larch3
D=$(mktemp -d)
for d in d6 d7
do
    cap=64000000000
    second=26000000000
    if [[ $d == d7 ]]
    then
        cap=128000000000
        second=58000000000
    fi
    tree=$T/repeat/$d/solution/witness.pb
    publication/benchmark-r17-integer.sh "$L" "$tree" "$D/$d-long" 4 "$cap"
    publication/benchmark-r17-integer.sh "$L" "$tree" "$D/$d-restart" 6 "$cap" 12000000000 "$second"
done
publication/benchmark-r17-integer-next.sh "$L" "$D/d7-restart" "$D/d7-next" 4 1296
publication/benchmark-r17-integer-summary.sh "$D" >"$D/results.tsv"
publication/benchmark-r17-integer-history.sh "$A" >"$D/history.tsv"
~~~
