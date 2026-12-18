# R14 · Should the certifier change its partition?

[R13](R13.md) forced two d4 exchanges. The intrinsic floor fell by five
and the rotated receipt lost 23 verified points relative to its parent.
A different partition can open useful rows later. The first question
is whether taking that risk is justified by any measurable benefit
at the time of the exchange.

The [native selector](../src/topology_certify_rotate.cpp) compares
keeping the checked parent with exchanging one pair of original sites.
Use `refit --resume PARENT --out NEW --fast --rotate 1 --selective`.
Add `--history` for the pricing records and `--rounds N` for subsequent
growth. Omitting `--selective` keeps the original forced rotation policy.
The selector consumes the freshly priced parent slate, its verified
premises and original observations. It has no access to a historical donor.

## Choices and accounting

1. **Nominate exchanges.** The original search ranks up to 24 blocks
   using occurrence peaks, total pressure, bridge slack and a seeded
   tie break. It keeps up to four lanes per block. A census of the
   projected words, including the reference, scores every exchange
   except singleton against singleton. The first screen prefers moves
   preserving both distinct counts. It subtracts the paid exposure
   of the two blocks from the original nomination score. A bit mask
   records each charged bridge, clause or incidence and the union of
   all ingredient masks for each charged cut. Losing both operands of
   a cut incurs a single debit.
2. **Check the floors.** Reprice up to 48 exchanges with the count and
   metric procedures on the two changed blocks. Prefer moves preserving
   both old floors. Rank within that group by floor gain plus capped
   split pressure less the screened debit. Rebuild up to four complete
   partitions with the ordinary structural engine. If the local screen
   finds no safe move, rebuild its best rejected exchange for diagnosis.
   The final decision requires every rebuilt block to retain at least
   its previous floor. This includes unchanged blocks with explicit
   proof goals.
3. **Measure actual eligibility in the rebuilt partition.** Recreate
   its PLAN2 weight catalogue, including mandatory bridge crossings.
   Run the [dependency mapper](../src/topology_certify_dependencies.cpp)
   with that target and the entire parent recipe. It checks shared
   blocks by their sites, remaps premises and labels, can independently
   recover eligible two-site weights and drops cuts with any missing
   operand. A formerly unpaid operand can therefore cost a paid cut.
   New target row ordinals and deduplicated aliases have no bearing
   on whether a donor row is available.
4. **Compare against staying.** Replay the parent packing to get the
   common denominator \(D\) and the cleared integer multiplier \(m_i\)
   of each paid row. For row mass \(q_i\) and row divisor \(d_i\),
   \(m_i=D q_i / d_i\). If \(U\) is the set of paid parent rows
   unavailable under the rebuilt mapping and \(b_i\) is the integer
   right side, the gross lost payment is \(L/D\), where
   \(L=\sum_{i\in U} m_i b_i\). This uses the exact rational slate,
   including row divisors. No loss is inferred from a floating dual.

For each changed block, sum the positive prices of original occurrences
whose named ranks split into different projected words after the exchange.
Each class contributes once even if many tips split off. Let \(s\) be
the combined sum, \(p=\lfloor 10^6s/(1+s)\rfloor\) and \(g\) the
change in the sum of certified block floors. Among candidates passing
the floor test, maximize

\[
   D(10^6 g+p) - 10^6 L.
\]

Staying scores zero and wins ties. The final comparison uses checked
integer arithmetic. Only the pressure feature is quantized. Dual prices
and earlier screens are heuristic. The bounded shortlist can miss
a better exchange.

**The lost payment is a gross opportunity cost.** Removing part of
a packing can leave occurrence capacity overdrawn. Repricing can also
find replacements or equivalent inequalities. Thus neither the score
nor the old objective minus the debit proves a new lower bound.
Each full test consumes metered work and memory. An accepted partition
must still obtain its own PLAN2 receipt and pass ordinary transfer,
refitting and independent verification. If the parent wins, the command
reuses its just-completed pricing for any requested growth.

## Reading an experiment

| Fields in `RESULT.json` | Interpretation |
|---|---|
| `screened`, `scored`, `evaluated` | Census, two-block repricing, full rebuild and dependency audit counts |
| `rejected_floor`, `rejected_loss` | Local floor declines with any full reassessment taking precedence, and fully tested safe moves scoring at most zero |
| `left`, `right`, `split_ppm` | One-based original sites and capped pressure of the winner or best fully evaluated rejection. Zero sites mean no viable pair was tested |
| `lost_rows`, `lost_cuts`, `lost_n`, `lost_d` | Paid primitives and paid cuts unavailable in that trial, and their combined exact gross debit |
| `no_change`, `intrinsic_before`, `intrinsic_after` | Actual choice and its structural floors. Staying leaves both floors equal |
| `unmapped_paid`, `unmapped_paid_cuts` | After an accepted exchange, compare the actual transfer to `lost_rows + lost_cuts` and `lost_cuts`. These counts are zero when staying |

Use the same parent and work caps for growth alone, forced exchange and
selective exchange. Charge the parent fit, every internal screen,
reconstruction, any nested receipt and its check, and downstream growth.
Report actual work as well as ceilings. If the selector stays, any
subsequent improvement belongs to growth. Compare against both the
11,044 native d4 endpoint and the 11,055 assisted endpoint recorded in
[R13](R13.tsv). Only verified integer improvements change a record.

[Regression tests](../tests/topology_certify/rotate.cpp) cover a
two-point floor gain, rejection of a double dependency loss, cut-only
payment with unpaid operands, different row divisors, retention of a
crossing clause, a pressure-only decision, an all-singleton partition
and exhaustion while assessing the final candidate.
