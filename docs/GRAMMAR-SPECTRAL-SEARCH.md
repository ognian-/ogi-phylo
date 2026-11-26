# Spectral steering for grammar edits

`tools/grammar_spectral_rank.py` orders a bounded set of legal grammar recipes
using signed attachment probes. Its output supplies candidate IDs and an ordered
list of named cut and recipe-family pairs. The producer can spend its next
generation or full-fold allowance at those cuts. Exact grammar evaluation,
independent original-column verification and Source publication still establish
scores and admissibility.

## Input and policies

```sh
python3 -B tools/grammar_spectral_rank.py packet.json schedule.json
```

The JSON packet supplies `candidates`, `scouts` and the parameters to
`prioritize`. A basis pins the current owner, original reference and original
observations by SHA-256. Every candidate has an ID, a typed `cut`, concrete
`inside` and `exterior` recipes, a family in `tile`, positive estimated quote
`cost` and a `geometry_rank`. The `additive` value is the whole price extrapolated
from two already paid singleton scores. Use `null` before acquiring them.
`support` contains original column and weight pairs, or `null` for unavailable
support. `support_complete` can identify a sampled support. `scouts` maps a
subset of candidate IDs to observed signed terms at original columns. For an
integer column of weight `w`, a term is between `-2w` and `2w`.

The ranker uses a common probe set for geometry, preparatory singleton margin,
direct signed, peer average, and spectral controls. In spectral mode each
observed contact belongs to a graph at one typed cut and original column. A
contact joins the inside and exterior recipe arms. For incidence matrix `B`
and arm degree matrix `D`, the normalized contact operator is
`B D^-1 Bᵀ / 2`. It applies one hop to the measured signal, then reads the
filtered signal through each candidate's measured arms. Measured terms are
preserved. The report identifies unresolved sites and wholly unmeasured tiles.
The predicted terms supply priorities under a fixed work and candidate cap.
A deterministic reserve protects quiet, narrow and unmeasured regions.

`eligible_ids` can keep already priced common scouts in the signal while
omitting them from the deeper quote queue. The scheduler consumes the same
inputs before exact joint labels are opened. Treat `cost` as an allowance from
the producer, then report actual preparation, probe, full-fold and publication
costs separately. [Bounded ranking implementation](../tools/grammar_spectral_rank.py)

## Before and after

Use `aligned_signed_delta` on paid observations keyed by the same typed cut,
concrete legal recipes and original column in two owners. The caller proves
the correspondence of the two recipe geometries and the original observations.
Coordinates present on only one side and changes in weights remain explicit.
The `spectral-delta` policy uses positive estimated signed change per unit work
to break ties in current spectral priority. The recorded current score
forecast uses current observations. The delta stays an independent observation.

## Live controls

The quote allocation driver acquires legal pairs and exact singleton anchors,
freezes a shared scout panel and orders the remaining exact pair prices. A
second driver freezes cheap nested regrouping recipes, scouts selected
columns, and opens the full inner folds only for the selected queue. It can
repeat on a newly verified owner. The two controls charge different
acquisition stages. Report the effects of quote ordering and pre-fold
selection separately. Native union and chart publication can consume their
verified TREEs with the [grammar union recorder](GRAMMAR-UNION.md).

The [prospective experiment and reproduction](../../ogi-phylo-results/grammar-spectral-prospective/PROTOCOL.md)
pin the input owners, exact evaluator, held test case and quote budgets.
Run the focused host tests with:

```sh
python3 -B -m unittest discover -s tests/grammar_spectral
```
